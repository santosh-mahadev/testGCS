#include "drishti/map_core.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <fstream>
#include <stdexcept>
#include <limits>
#include <chrono>
#include <cmath>
#include <numbers>
#include <random>

namespace drishti::maps {
namespace {
constexpr std::size_t maxTile = 4 * 1024 * 1024;
bool safeId(const std::string& s) {
    return !s.empty() && s.size() <= 80 &&
        std::all_of(s.begin(), s.end(), [](unsigned char c) {
            return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                   (c >= '0' && c <= '9') || c == '-' || c == '_';
        });
}
bool licensed(const Provider& p) {
    return p.cachePolicy == CachePolicy::LicensedPersistent &&
        !p.offlineLicenseReference.empty();
}
void validate(const Provider& p, Tile t) {
    if (!safeId(p.id) || !validTile(t) || p.attribution.empty())
        throw std::invalid_argument("Invalid provider identity, attribution or tile coordinates");
}
void replaceAll(std::string& s, const std::string& token, const std::string& value) {
    std::size_t pos = 0;
    while ((pos = s.find(token, pos)) != std::string::npos) {
        s.replace(pos, token.size(), value); pos += value.size();
    }
}
}
bool validTile(Tile t) {
    if (t.z < 0 || t.z > 23) return false;
    const auto n = std::uint32_t{1} << t.z;
    return t.x < n && t.y < n;
}
Tile tileFromLatLon(double latitude, double longitude, int zoom) {
    if (!std::isfinite(latitude) || !std::isfinite(longitude) || zoom < 0 || zoom > 23 ||
        latitude < -90 || latitude > 90 || longitude < -180 || longitude > 180)
        throw std::invalid_argument("Invalid geographic coordinates");
    const double n = static_cast<double>(std::uint32_t{1} << zoom);
    const auto rad = std::clamp(latitude,-85.05112878,85.05112878) * std::numbers::pi / 180.0;
    const double x = (longitude+180.0)/360.0*n;
    const double y = (1.0-std::asinh(std::tan(rad))/std::numbers::pi)/2.0*n;
    const auto bound=[n](double v){return static_cast<std::uint32_t>(std::clamp(std::floor(v),0.0,n-1.0));};
    return {zoom,bound(x),bound(y)};
}
std::string tileUrl(const Provider& p, Tile t) {
    validate(p, t);
    auto url = p.urlTemplate;
    if (!url.starts_with("https://") || url.find("{z}") == std::string::npos ||
        url.find("{x}") == std::string::npos || url.find("{y}") == std::string::npos)
        throw std::invalid_argument("Authorized provider must supply an HTTPS XYZ template");
    replaceAll(url, "{z}", std::to_string(t.z));
    replaceAll(url, "{x}", std::to_string(t.x));
    replaceAll(url, "{y}", std::to_string(t.y));
    if (url.find_first_of("{}\r\n") != std::string::npos) throw std::invalid_argument("Unsupported XYZ template");
    return url;
}
bool validRaster(const Bytes& d) {
    if (d.size() < 12 || d.size() > maxTile) return false;
    const std::array<unsigned char,8> png{137,80,78,71,13,10,26,10};
    const bool pngHeader = std::equal(png.begin(), png.end(), d.begin());
    const bool jpeg = d[0] == 0xff && d[1] == 0xd8 && d[d.size()-2] == 0xff && d.back() == 0xd9;
    const bool webp = d[0]=='R' && d[1]=='I' && d[2]=='F' && d[3]=='F' &&
                     d[8]=='W' && d[9]=='E' && d[10]=='B' && d[11]=='P';
    return pngHeader || jpeg || webp;
}
std::filesystem::path TileStore::path(const Provider& p, Tile t) const {
    validate(p,t);
    return root_ / p.id / std::to_string(t.z) / std::to_string(t.x) /
           (std::to_string(t.y) + ".tile");
}
std::optional<Bytes> TileStore::read(const Provider& p, Tile t) const {
    if (!licensed(p)) return std::nullopt;
    const auto f = path(p,t);
    std::error_code ec;
    const auto sz = std::filesystem::file_size(f,ec);
    if (ec || sz < 12 || sz > maxTile) return std::nullopt;
    std::ifstream in(f,std::ios::binary);
    if (!in) return std::nullopt;
    Bytes data(static_cast<std::size_t>(sz));
    if (!in.read(reinterpret_cast<char*>(data.data()),static_cast<std::streamsize>(sz)) ||
        !validRaster(data)) return std::nullopt;
    return data;
}
void TileStore::write(const Provider& p, Tile t, const Bytes& data) const {
    if (!licensed(p)) throw std::invalid_argument("Persistent cache requires a documented license");
    if (!validRaster(data)) throw std::invalid_argument("Invalid raster tile");
    const auto f = path(p,t);
    std::filesystem::create_directories(f.parent_path());
    static std::atomic_uint64_t counter{0};
    auto tmp = f;
    tmp += ".tmp-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) +
           "-" + std::to_string(++counter) + "-" + std::to_string(std::random_device{}());
    try {
        std::ofstream out(tmp,std::ios::binary | std::ios::trunc);
        if (!out.write(reinterpret_cast<const char*>(data.data()),static_cast<std::streamsize>(data.size())))
            throw std::runtime_error("Cache write failed");
        out.close();
        if (!out) throw std::runtime_error("Cache close failed");
        std::filesystem::rename(tmp,f);
    } catch (...) {
        std::error_code ec;
        std::filesystem::remove(tmp,ec);
        throw;
    }
}
Reply TileService::tile(const Provider& p, Tile t, Mode mode) const {
    try {
        validate(p,t);
        if (mode != Mode::OnlineOnly) {
            if (auto d = store_.read(p,t)) return {Status::Cached,std::move(*d),"Offline licensed tile"};
        }
        if (mode == Mode::OfflineOnly) return {Status::Missing,{},"No licensed local tile coverage"};
        auto response = fetch_(tileUrl(p,t));
        if (!validRaster(response.data)) return {Status::Error,{},"Provider did not return a recognized raster tile"};
        if (mode == Mode::OnlineAndCache && licensed(p) && !response.noStore) {
            try { store_.write(p,t,response.data); }
            catch (...) { return {Status::Online,std::move(response.data),"Online tile; cache write failed"}; }
        }
        return {Status::Online,std::move(response.data),"Online tile"};
    } catch (...) {
        // Do not include URLs or credentials in operator-facing errors.
        return {Status::Error,{},"Tile unavailable; check provider settings and network"};
    }
}
}
