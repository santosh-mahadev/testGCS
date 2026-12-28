#include "drishti/map_core.hpp"
#include <curl/curl.h>
#include <algorithm>
#include <cctype>
#include <memory>
#include <stdexcept>
#include <string_view>

namespace drishti::maps {
namespace {
constexpr std::size_t limit = 4 * 1024 * 1024;
struct Response { Bytes bytes; bool allowedForever=false; bool restricted=false; };
std::size_t writeData(char* ptr, std::size_t size, std::size_t count, void* user) {
    auto& r = *static_cast<Response*>(user);
    if (size != 0 && count > limit/size) return 0;
    const auto n = size*count;
    if (n > limit-r.bytes.size()) return 0;
    try { r.bytes.insert(r.bytes.end(),ptr,ptr+n); return n; } catch (...) { return 0; }
}
std::size_t headerData(char* ptr, std::size_t size, std::size_t count, void* user) {
    auto& r = *static_cast<Response*>(user);
    if (size != 0 && count > 65536/size) return 0;
    const auto n = size*count;
    try {
        std::string s(ptr,n);
        std::transform(s.begin(),s.end(),s.begin(),[](unsigned char c){return std::tolower(c);});
        if (s.starts_with("http/")) { r.allowedForever=false; r.restricted=false; }
        // Conservative: persistent offline copy requires an explicit provider opt-in,
        // immutable/public cache semantics, and separately documented offline rights.
        if (s.starts_with("cache-control:")) {
            if (s.find("no-store")!=std::string::npos || s.find("private")!=std::string::npos ||
                s.find("no-cache")!=std::string::npos || s.find("revalidate")!=std::string::npos ||
                s.find("max-age")!=std::string::npos)
                r.restricted=true;
        }
        if (s.starts_with("x-drishti-offline-permitted:")) {
            auto value = s.substr(s.find(':')+1);
            auto a=value.find_first_not_of(" \t\r\n"), b=value.find_last_not_of(" \t\r\n");
            r.allowedForever = a!=std::string::npos && value.substr(a,b-a+1)=="true";
        }
        return n;
    } catch (...) { return 0; }
}
}
NetworkReply fetchHttpsTile(const std::string& url) {
    static const auto init = curl_global_init(CURL_GLOBAL_DEFAULT);
    if (init != CURLE_OK || !url.starts_with("https://")) throw std::runtime_error("Invalid HTTPS provider");
    std::unique_ptr<CURL,decltype(&curl_easy_cleanup)> curl(curl_easy_init(),curl_easy_cleanup);
    if (!curl) throw std::runtime_error("HTTPS initialization failed");
    Response r;
    curl_easy_setopt(curl.get(),CURLOPT_URL,url.c_str());
    curl_easy_setopt(curl.get(),CURLOPT_PROTOCOLS_STR,"https");
    curl_easy_setopt(curl.get(),CURLOPT_FOLLOWLOCATION,0L);
    curl_easy_setopt(curl.get(),CURLOPT_CONNECTTIMEOUT_MS,4000L);
    curl_easy_setopt(curl.get(),CURLOPT_TIMEOUT_MS,12000L);
    curl_easy_setopt(curl.get(),CURLOPT_NOSIGNAL,1L);
    curl_easy_setopt(curl.get(),CURLOPT_SSL_VERIFYPEER,1L);
    curl_easy_setopt(curl.get(),CURLOPT_SSL_VERIFYHOST,2L);
    curl_easy_setopt(curl.get(),CURLOPT_USERAGENT,"Drishti-MapCore-Prototype/0.1");
    curl_easy_setopt(curl.get(),CURLOPT_WRITEFUNCTION,writeData);
    curl_easy_setopt(curl.get(),CURLOPT_WRITEDATA,&r);
    curl_easy_setopt(curl.get(),CURLOPT_HEADERFUNCTION,headerData);
    curl_easy_setopt(curl.get(),CURLOPT_HEADERDATA,&r);
    auto result=curl_easy_perform(curl.get());
    long code=0;
    curl_easy_getinfo(curl.get(),CURLINFO_RESPONSE_CODE,&code);
    if (result!=CURLE_OK || code!=200) throw std::runtime_error("HTTPS tile request failed");
    return {std::move(r.bytes),r.restricted || !r.allowedForever};
}
}
