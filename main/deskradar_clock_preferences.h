// deskradar_clock_preferences.h — application-specific preferences.
//
// Extends BaseConfig (SSID / password / TZ / logLevel) with the Deskradar
// settings: OpenWeatherMap credentials, the radar/clock centre location,
// the airport code shown on the board, and the view/range/units options
// that the desktop prototype exposes through its setup panel.
//
// Latitude/longitude are stored as degrees x 1e7 in int32 fields
// (PREF_INT) — matches the reference firmware's e7 convention, keeps the
// airport DB math integer, and avoids needing a float preference type.

#pragma once

#include "ESP32NTPClock.h"

struct DeskradarConfig : public BaseConfig {
    char owmApiKey[MAX_PREF_STRING_LEN];
    char owmCity[MAX_PREF_STRING_LEN];   // e.g. "South Plainfield,NJ,US"
    char airport[16];                    // ICAO shown in the board header, e.g. "KEWR"

    int32_t radarLatE7;                  // centre latitude  x 1e7
    int32_t radarLonE7;                  // centre longitude x 1e7

    int32_t rangeIndex;                  // 0..3 -> 5 / 10 / 15 / 25 km ring
    int32_t useMiles;                    // 0 = km / degC, 1 = miles / degF
    int32_t showRunways;                 // 0/1 runway overlay
    int32_t clock24h;                    // 0 = 12h, 1 = 24h
    int32_t viewMode;                    // 0 normal, 1 clock only, 2 radar only

    bool showStartupAnimation;
};

class DeskradarClockPreferences : public BasePreferences {
public:
    DeskradarClockPreferences();

    void getPreferences() override;
    void putPreferences() override;
    void dumpPreferences() override;

    DeskradarConfig config;

    double lat() const { return config.radarLatE7 / 1e7; }
    double lon() const { return config.radarLonE7 / 1e7; }
};
