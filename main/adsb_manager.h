// adsb_manager.h — live traffic from the adsb.fi open-data API.
//
// Ported from .reference/ESP32-Plane-Radar/src/services/adsb_client.cpp,
// Arduino HTTPClient -> esp_http_client + cJSON. Modelled on the shape of
// the engine's WeatherManager: construct with a "should I run" predicate,
// call update() from the app loop, read list()/count().
//
// The fetch is synchronous on the app loop for now (bounded by a 10 s
// timeout); moving it to its own task is a later optimisation.

#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

namespace adsb {

struct Aircraft {
    float lat = 0, lon = 0;
    float noseDeg = 0, trackDeg = 0, gsKnots = 0;
    char  callsign[9] = {};
    char  type[5] = {};
    char  alt[12] = {};
};

constexpr size_t kMaxAircraft = 64;
constexpr uint32_t kFetchIntervalMs = 3000;   // adsb.fi public limit: 1 req/s

class AdsbManager {
public:
    // `okToFetch` gates the poll (typically: WiFi up && FSM RUNNING_NORMAL).
    // `centerLat`/`centerLon` and `fetchRadiusKm` are read fresh each poll.
    AdsbManager(std::function<bool()> okToFetch,
                std::function<double()> centerLat,
                std::function<double()> centerLon,
                std::function<float()> fetchRadiusKm,
                std::function<bool()> showGround);

    // Spawn the fetch task. The TLS handshake to adsb.fi needs more stack
    // than the app loop has, so the fetch runs on its own generous stack
    // rather than synchronously in loop().
    void start();

    // Snapshot: copies up to kMaxAircraft into `out`, returns the count.
    size_t snapshot(Aircraft* out, size_t cap) const;
    size_t count() const;
    bool   online() const { return _online; }

private:
    void fetchOnce();
    static void taskTramp(void* arg);
    void taskLoop();

    std::function<bool()>   _ok;
    std::function<double()> _lat;
    std::function<double()> _lon;
    std::function<float()>  _radiusKm;
    std::function<bool()>   _showGround;

    Aircraft _list[kMaxAircraft];
    size_t   _count = 0;
    bool     _online = false;
    int64_t  _lastFetchMs = -100000;
    mutable SemaphoreHandle_t _mutex;
};

}  // namespace adsb
