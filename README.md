# testGCS

A standalone Drishti map-provider and offline-cache engineering testbed. C++20, libcurl, optional Qt 6 Widgets. No vehicle control, login credentials, or third-party imagery are bundled.

## Build (Ubuntu)

    sudo apt install g++ cmake libcurl4-openssl-dev qt6-base-dev
    cmake -S . -B build
    cmake --build build
    ctest --test-dir build --output-on-failure
    ./build/testGCS demo ./cache

Optional GUI:

    ./build/testGCS_GUI

The CLI demonstrates an original synthetic tile, saves it in a source-specific cache, reopens the cache independently with network disabled, and identifies missing coverage. Qt provides a 3×3 tile viewport, provider selection, geographic coordinates, zoom, attribution, and online-only / cache-first / offline-only modes. The GUI is optional and has not been built or run in the available environment.

To test in the GUI, choose **Synthetic cache demo**, **Cache first**, then **Load map area**. Change to **Offline only** and load again to verify local retrieval. The synthetic data is not actual satellite imagery. For an authorized HTTPS XYZ source, fill the endpoint template, provider ID and attribution. No key is needed for a source that legitimately provides keyless access.

## Google Maps status

Google-specific keyless access and Google imagery offline storage are **not implemented**. Google Map Tiles API uses authentication and the standard terms limit offline storage. Mission Planner's legacy undocumented tile requests are not authorization for Drishti. Obtain the applicable authorization and service configuration before adding any Google imagery adapter. Do not use a keyless workaround or turn on persistent caching for Google imagery under standard terms.

For a source with independently documented permanent offline data rights, MapCore permits local storage after license configuration and an explicit opt-in response header from the authorized server. The custom header is not a standard service feature; it is intended for operator-managed servers. Expiring/no-store resources are not persisted. See [MapCore design](docs/MAPCORE.md).

## Verification status

The C++ core and CLI were compiled using g++ and libcurl; synthetic tests and the cache-restart demo passed. Qt SDK and CMake were unavailable in the build environment. The GUI source and CMake configuration are provided but remain unverified on an actual Qt installation. HTTPS transport was linked but not exercised against live tile services. The app is a desktop visualization prototype, not flight-ready software.

## Sources

- [Google Map Tiles API](https://developers.google.com/maps/documentation/tile/overview)
- [Google Map Tiles policies](https://developers.google.com/maps/documentation/tile/policies)
- [Mission Planner repository](https://github.com/ArduPilot/MissionPlanner) — architectural reference, no source copied.
