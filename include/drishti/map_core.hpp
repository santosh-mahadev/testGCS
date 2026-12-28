#pragma once
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace drishti::maps {
using Bytes = std::vector<unsigned char>;
struct Tile { int z; std::uint32_t x, y; };
enum class Mode { OnlineOnly, OnlineAndCache, OfflineOnly };
enum class Status { Online, Cached, Missing, Error };
enum class CachePolicy { Disabled, LicensedPersistent };
struct Provider {
    std::string id, attribution, urlTemplate;
    CachePolicy cachePolicy = CachePolicy::Disabled;
    std::string offlineLicenseReference;
};
struct Reply { Status status; Bytes data; std::string message; };
struct NetworkReply { Bytes data; bool noStore = true; };
using Fetch = std::function<NetworkReply(const std::string&)>;
bool validTile(Tile t);
Tile tileFromLatLon(double latitude, double longitude, int zoom);
std::string tileUrl(const Provider& provider, Tile t);
bool validRaster(const Bytes& data);
class TileStore {
    std::filesystem::path root_;
    std::filesystem::path path(const Provider&, Tile) const;
public:
    explicit TileStore(std::filesystem::path root) : root_(std::move(root)) {}
    std::optional<Bytes> read(const Provider&, Tile) const;
    void write(const Provider&, Tile, const Bytes&) const;
};
class TileService {
    TileStore store_;
    Fetch fetch_;
public:
    TileService(TileStore store, Fetch fetch) : store_(std::move(store)), fetch_(std::move(fetch)) {}
    Reply tile(const Provider&, Tile, Mode) const;
};
NetworkReply fetchHttpsTile(const std::string& url);
}
