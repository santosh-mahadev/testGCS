# Drishti GCS — MapCore prototype v0.1
Vyom Drones | C++20 | 28 December 2026

## Status and scope

Standalone map-provider library for the proposed Drishti Qt/QML application. No production Drishti
application source repository was available; this is new starter code, not an integration
into a running GCS. No aircraft connections, vehicle commands or hardware control are included.

This implements the provider/cache architecture used by tile-based map applications:
- XYZ tile addressing with Web Mercator coordinate conversion.
- Configurable HTTPS tile source (can be keyless when the operator has authorized access).
- Online-only, cache-first and strictly offline modes; explicit missing-coverage status.
- Isolated, persistent file cache for sources that authorize permanent offline storage.
- Bounded HTTPS responses, TLS verification, timeouts, no redirect following, and a
  conservative persistent-storage gate.
- Attribution and license-reference fields available to the future renderer.
- Injectable transport for tests and integration into Qt worker threads.

**Google-specific implementation is not included.** Mission Planner's legacy Google
provider requests tiles through undocumented URLs; no Google tile usage agreement for
Drishti has been established. Google's standard Map Tiles API requires authentication
and restricts offline storage. Do not configure undocumented Google endpoints or cache
Google imagery merely because another GCS does so. Obtain an authorized source and its
specific usage terms first. This prototype is not a Google API client and does not
implement session creation, API-key management or Google attribution rendering.

The custom HTTP response header `X-Drishti-Offline-Permitted: true` is intended ONLY
for an operator-controlled authorized tile server that explicitly permits persistent
offline copies; it is not a standard Google or general map-provider header. It must be
combined with a documented provider license reference. The HTTPS transport declines
persistent storage for any response with restrictive or time-bounded cache directives.
For protected imagery, neither this header nor enabling a software setting creates a license.

## Build on Ubuntu

Install the compiler, CMake and libcurl development package:

    sudo apt install g++ cmake libcurl4-openssl-dev
    cmake -S . -B build
    cmake --build build
    ctest --test-dir build --output-on-failure

Alternative direct build:

    g++ -std=c++20 -Wall -Wextra -Wpedantic -Werror -I include \
      src/map_core.cpp src/https_fetch.cpp tests/test_map_core.cpp -lcurl -o mapcore_tests
    ./mapcore_tests

## Integration example (not a runnable GUI)

    #include "drishti/map_core.hpp"
    using namespace drishti::maps;

    Provider provider{
        "licensed-satellite-v1",
        "Imagery attribution supplied by the licensed provider",
        "https://example.invalid/{z}/{x}/{y}.png",
        CachePolicy::LicensedPersistent,
        "Replace with the actual written offline-use authorization"
    };

    TileService service{
        TileStore("/path/to/private/drishti-map-cache"),
        fetchHttpsTile
    };

    auto tile = tileFromLatLon(0.0,0.0,12);
    auto result = service.tile(provider,tile,Mode::OfflineOnly);

The example domain is deliberately nonfunctional. Replace it only with a source
authorized for the intended use. Change the provider ID when its URL, imagery version
or license changes so old cache content is not confused with new imagery.

Use `Mode::OnlineOnly` with `CachePolicy::Disabled` for sources that do not
permit offline storage. To load an owned raster tile already on disk, call
`TileStore::write` with its bytes and a provider identity whose permanent offline
rights have actually been verified. The cache uses provider/z/x/y.tile paths.

## Integrating into Qt/QML

1. Add this directory as a CMake subdirectory and link drishti_mapcore.
2. Wrap TileService in an application-owned QObject or renderer source adapter.
3. Run blocking network and disk operations in worker threads with bounded concurrency;
   do not block the QML/telemetry thread. Marshal results back to Qt's GUI thread.
4. Decode the bytes using QImage; discard decode failures. Display an explicit blank or
   missing-coverage placeholder if no tile is available.
5. Render provider attribution as required by that provider, always visible. Display
   online/offline state and errors. Keep map source selection separate from telemetry.
6. Add package import (MBTiles/GeoTIFF), local coverage management, quota/eviction,
   purge on license change, cancellation/deduplication, source version tracking and
   time-limited HTTP caching before production. They are not implemented in v0.1.
7. Add secure provider configuration, endpoint allow-listing and protected credential
   storage where applicable. Do not log URL secrets.
8. Validate actual map rendering, pan/zoom performance and offline restart on a Qt 6
   workstation. The Qt/QML adapter itself has not been written or tested here.

Use private app storage; do not make the cache root writable by untrusted users.
The prototype accepts recognized image signatures only; it does not fully decode tiles,
implement a production cache manager, use MBTiles/SQLite, or implement an official
Google Maps session client. The cache-first mode assumes specifically licensed
persistent imagery; it is unsuitable for sources with expiring data.

## Verification

The native C++ tests run entirely with a synthetic transport; no map imagery was
downloaded. Assertions verify coordinate handling, XYZ URL expansion, no network
during offline use, persistent retrieval after restart, missing coverage, error
handling, provider/license separation and no-store behavior. The HTTP transport
was compiled and linked but not exercised against a live server.

## References

- Mission Planner source: https://github.com/ArduPilot/MissionPlanner
- Google Map Tiles API: https://developers.google.com/maps/documentation/tile/overview
- Google tile policies: https://developers.google.com/maps/documentation/tile/policies
- Drishti SRS v0.1: independent Ubuntu-first C++20 / Qt 6 / QML design,
  requirement PLN-01 (licensed local tiles, missing coverage warning).
