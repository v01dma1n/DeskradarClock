// deskradar_clock_preferences.h — application-specific preferences.
//
// Extends BaseConfig (SSID / password / TZ / logLevel) with the Deskradar
// settings: OpenWeatherMap credentials, the radar/clock centre location,
// the airport code shown on the board, and the view/range/units options
// that the desktop prototype exposes through its setup panel.
//
// Latitude/longitude are decimal-degree strings in the portal ("40.5798",
// "-74.4116") — parsed to double on read via strtod (same as the
// reference firmware's radar_location.cpp). strtod is the parse side, not
// the fragile printf %f format side.

#pragma once

#include "ESP32NTPClock.h"

// Every PREF_STRING buffer MUST be MAX_PREF_STRING_LEN bytes — the portal's
// applyFormBody() strncpy's MAX_PREF_STRING_LEN-1 into str_pref regardless
// of the field's real width and NUL-terminates at [MAX_PREF_STRING_LEN-1].
// A shorter buffer gets its trailing struct fields zeroed on save.
struct DeskradarConfig : public BaseConfig {
    char owmApiKey[MAX_PREF_STRING_LEN];
    char owmCity[MAX_PREF_STRING_LEN];   // e.g. "South Plainfield,NJ,US"
    char airport[MAX_PREF_STRING_LEN];   // ICAO shown in the board header, e.g. "KEWR"

    char latitude[MAX_PREF_STRING_LEN];  // decimal degrees, e.g. "40.5798"
    char longitude[MAX_PREF_STRING_LEN]; // decimal degrees, e.g. "-74.4116"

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

    double lat() const;   // parsed + range-checked, falls back to the Schiphol default
    double lon() const;
};
