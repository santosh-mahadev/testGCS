#include "drishti/map_core.hpp"
#include <filesystem>
#include <iostream>
#include <fstream>
#include <stdexcept>
#include <string>

using namespace drishti::maps;
namespace {
const char* statusName(Status s) {
    switch(s) {
      case Status::Online:return "ONLINE";
      case Status::Cached:return "CACHED";
      case Status::Missing:return "MISSING";
      case Status::Error:return "ERROR";
    }
    return "ERROR";
}
// Original synthetic one-pixel PNG fixture generated locally.
const Bytes fixture={137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,1,0,0,0,1,8,2,0,0,0,144,119,83,222,0,0,0,12,73,68,65,84,120,156,99,144,175,74,5,0,1,186,0,255,213,30,50,81,0,0,0,0,73,69,78,68,174,66,96,130};
}
int main(int argc,char** argv) {
    if (argc!=3 || std::string(argv[1])!="demo") {
        std::cout<<"testGCS map cache demo\nUsage: testGCS demo <private-cache-directory>\n";
        return argc==1 ? 0 : 2;
    }
    const auto root=std::filesystem::path(argv[2]);
    const Provider p{"synthetic-demo-v1","Original synthetic demonstration tile","https://example.invalid/{z}/{x}/{y}.png",CachePolicy::LicensedPersistent,"OWN-SYNTHETIC"};
    const Tile t=tileFromLatLon(0.0,0.0,3);
    std::size_t networkCalls=0;
    const TileService fill(TileStore(root),[&](const std::string&){++networkCalls;return NetworkReply{fixture,false};});
    const auto first=fill.tile(p,t,Mode::OnlineAndCache);
    // Restart service with a transport that cannot succeed.
    const TileService offline(TileStore(root),[&](const std::string&)->NetworkReply{
        ++networkCalls;throw std::runtime_error("Network disabled");
    });
    const auto second=offline.tile(p,t,Mode::OfflineOnly);
    const auto empty=offline.tile(p,{3,0,0},Mode::OfflineOnly);
    std::cout<<"Source: "<<p.attribution<<"\n"
             <<"Tile: "<<t.z<<"/"<<t.x<<"/"<<t.y<<"\n"
             <<"Initial fetch: "<<statusName(first.status)<<"\n"
             <<"Offline restart: "<<statusName(second.status)<<"\n"
             <<"Uncached coverage: "<<statusName(empty.status)<<"\n"
             <<"Synthetic transport calls: "<<networkCalls<<"\n";
    if ((first.status!=Status::Online && first.status!=Status::Cached) ||
         second.status!=Status::Cached || second.data!=fixture ||
         empty.status!=Status::Missing || networkCalls>1) return 1;
    return 0;
}
