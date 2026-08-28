#include "deskradar_clock_preferences.h"

#include <cstdlib>
#include <cstring>

static constexpr const char* KEY_OWM_KEY      = "owm_key";
static constexpr const char* KEY_OWM_CITY     = "owm_city";
static constexpr const char* KEY_AIRPORT      = "airport";
static constexpr const char* KEY_LAT          = "lat";
static constexpr const char* KEY_LON          = "lon";
static constexpr const char* KEY_RANGE_IDX    = "range_idx";
static constexpr const char* KEY_USE_MILES    = "use_miles";
static constexpr const char* KEY_SHOW_RWYS    = "show_rwys";
static constexpr const char* KEY_CLOCK_24H    = "clock_24h";
static constexpr const char* KEY_VIEW_MODE    = "view_mode";
static constexpr const char* KEY_SHOW_STARTUP = "show_startup";

// Amsterdam / Schiphol.
static constexpr const char* DEF_LAT = "52.3676";
static constexpr const char* DEF_LON = "4.9041";

static double parseCoord(const char* s, double lo, double hi, double fallback) {
    if (!s || !s[0]) return fallback;
    char* end = nullptr;
    const double v = strtod(s, &end);
    if (end == s || (end && *end != '\0')) return fallback;
    if (v < lo || v > hi) return fallback;
    return v;
}

DeskradarClockPreferences::DeskradarClockPreferences()
    : BasePreferences(config) {
    std::memset(&config, 0, sizeof(config));
    std::strcpy(config.latitude, DEF_LAT);
    std::strcpy(config.longitude, DEF_LON);
    config.rangeIndex = 2;   // 15 km ring — friendlier default for spotting
    config.useMiles   = 0;
    config.showRunways = 1;
    config.clock24h    = 1;
    config.viewMode    = 0;
    config.showStartupAnimation = true;
}

double DeskradarClockPreferences::lat() const {
    return parseCoord(config.latitude, -90.0, 90.0, strtod(DEF_LAT, nullptr));
}
double DeskradarClockPreferences::lon() const {
    return parseCoord(config.longitude, -180.0, 180.0, strtod(DEF_LON, nullptr));
}

void DeskradarClockPreferences::getPreferences() {
    BasePreferences::getPreferences();
    if (!openNvs(false)) return;

    readString(KEY_OWM_KEY,  config.owmApiKey, sizeof(config.owmApiKey));
    readString(KEY_OWM_CITY, config.owmCity,   sizeof(config.owmCity));
    readString(KEY_AIRPORT,  config.airport,   sizeof(config.airport));
    readString(KEY_LAT,      config.latitude,  sizeof(config.latitude));
    readString(KEY_LON,      config.longitude, sizeof(config.longitude));
    if (!config.latitude[0])  std::strcpy(config.latitude, DEF_LAT);
    if (!config.longitude[0]) std::strcpy(config.longitude, DEF_LON);
    config.rangeIndex  = readInt(KEY_RANGE_IDX, 2);
    config.useMiles    = readInt(KEY_USE_MILES, 0);
    config.showRunways = readInt(KEY_SHOW_RWYS, 1);
    config.clock24h    = readInt(KEY_CLOCK_24H, 1);
    config.viewMode    = readInt(KEY_VIEW_MODE, 0);
    config.showStartupAnimation = readBool(KEY_SHOW_STARTUP, true);

    if (config.rangeIndex < 0 || config.rangeIndex > 3) config.rangeIndex = 2;
    if (config.viewMode  < 0 || config.viewMode  > 2)   config.viewMode  = 0;

    closeNvs();
}

void DeskradarClockPreferences::putPreferences() {
    BasePreferences::putPreferences();
    if (!openNvs(true)) return;

    writeString(KEY_OWM_KEY,  config.owmApiKey);
    writeString(KEY_OWM_CITY, config.owmCity);
    writeString(KEY_AIRPORT,  config.airport);
    writeString(KEY_LAT,      config.latitude);
    writeString(KEY_LON,      config.longitude);
    writeInt(KEY_RANGE_IDX, config.rangeIndex);
    writeInt(KEY_USE_MILES, config.useMiles);
    writeInt(KEY_SHOW_RWYS, config.showRunways);
    writeInt(KEY_CLOCK_24H, config.clock24h);
    writeInt(KEY_VIEW_MODE, config.viewMode);
    writeBool(KEY_SHOW_STARTUP, config.showStartupAnimation);

    closeNvs();
}

void DeskradarClockPreferences::dumpPreferences() {
    BasePreferences::dumpPreferences();
    LOGDBG("Pref=%s: %s", KEY_OWM_KEY,  config.owmApiKey[0] ? "(set)" : "(empty)");
    LOGDBG("Pref=%s: %s", KEY_OWM_CITY, config.owmCity);
    LOGDBG("Pref=%s: %s", KEY_AIRPORT,  config.airport);
    LOGDBG("Pref=%s: %s", KEY_LAT,      config.latitude);
    LOGDBG("Pref=%s: %s", KEY_LON,      config.longitude);
    LOGDBG("Pref=%s: %d",   KEY_RANGE_IDX, (int)config.rangeIndex);
    LOGDBG("Pref=%s: %d",   KEY_USE_MILES, (int)config.useMiles);
    LOGDBG("Pref=%s: %d",   KEY_SHOW_RWYS, (int)config.showRunways);
    LOGDBG("Pref=%s: %d",   KEY_CLOCK_24H, (int)config.clock24h);
    LOGDBG("Pref=%s: %d",   KEY_VIEW_MODE, (int)config.viewMode);
    LOGDBG("Pref=%s: %s",   KEY_SHOW_STARTUP,
           config.showStartupAnimation ? "yes" : "no");
}
