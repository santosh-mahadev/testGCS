#include "drishti/map_core.hpp"
#include <cassert>
#include <chrono>
#include <iostream>
#include <stdexcept>
using namespace drishti::maps;
int main() {
    auto root=std::filesystem::temp_directory_path()/("drishti-mapcore-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    const Bytes mock{137,80,78,71,13,10,26,10,0,0,0,0}; // signature fixture, not a decodable image
    Provider p{"own-tiles","Vyom Drones synthetic test data","https://example.invalid/{z}/{x}/{y}.png",CachePolicy::LicensedPersistent,"SYNTHETIC-FIXTURE"};
    Tile a{7,10,22}, b{7,11,22};
    assert(validTile(a) && !validTile({2,4,0}) && !validTile({-1,0,0}) && !validTile({24,0,0}));
    auto origin=tileFromLatLon(0,0,2); assert(origin.x==2 && origin.y==2);
    assert(validTile(tileFromLatLon(90,180,23)));
    assert(tileUrl(p,a)=="https://example.invalid/7/10/22.png");
    bool requested=false;
    TileService service(TileStore(root),[&](const std::string&){requested=true;return NetworkReply{mock,false};});
    assert(service.tile(p,a,Mode::OfflineOnly).status==Status::Missing && !requested);
    assert(service.tile(p,a,Mode::OnlineAndCache).status==Status::Online && requested);
    requested=false;
    assert(service.tile(p,a,Mode::OfflineOnly).status==Status::Cached && !requested);
    TileService restart(TileStore(root),[](const std::string&)->NetworkReply{throw std::runtime_error("No network");});
    assert(restart.tile(p,a,Mode::OfflineOnly).data==mock);
    assert(restart.tile(p,b,Mode::OfflineOnly).status==Status::Missing);
    assert(restart.tile(p,b,Mode::OnlineAndCache).status==Status::Error);
    Provider restricted{"online-only","Provider","https://example.invalid/{z}/{x}/{y}",CachePolicy::Disabled,{}};
    assert(service.tile(restricted,a,Mode::OnlineAndCache).status==Status::Online);
    assert(service.tile(restricted,a,Mode::OfflineOnly).status==Status::Missing);
    assert(service.tile(p,{7,129,0},Mode::OnlineOnly).status==Status::Error);
    Provider unsafe=p; unsafe.id="../escape";
    assert(service.tile(unsafe,a,Mode::OnlineAndCache).status==Status::Error);
    Provider unlicensed=p; unlicensed.id="unlicensed"; unlicensed.offlineLicenseReference.clear();
    assert(service.tile(unlicensed,a,Mode::OnlineAndCache).status==Status::Online);
    assert(service.tile(unlicensed,a,Mode::OfflineOnly).status==Status::Missing);
    TileService noStore(TileStore(root),[&](const std::string&){return NetworkReply{mock,true};});
    assert(noStore.tile(p,b,Mode::OnlineAndCache).status==Status::Online);
    assert(noStore.tile(p,b,Mode::OfflineOnly).status==Status::Missing);
    TileService invalid(TileStore(root),[](const std::string&){return NetworkReply{{1,2,3},false};});
    assert(invalid.tile(p,b,Mode::OnlineAndCache).status==Status::Error);
    std::filesystem::remove_all(root);
    std::cout<<"PASS: XYZ URL expansion, offline-only isolation, cache persistence, missing coverage, provider isolation, license and no-store gates, invalid input and network failure.\n";
}
