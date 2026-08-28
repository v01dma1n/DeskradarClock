#include "deskradar_clock_preferences.h"

#include <cstring>

static constexpr const char* KEY_OWM_KEY      = "owm_key";
static constexpr const char* KEY_OWM_CITY     = "owm_city";
static constexpr const char* KEY_AIRPORT      = "airport";
static constexpr const char* KEY_LAT_E7       = "lat_e7";
static constexpr const char* KEY_LON_E7       = "lon_e7";
static constexpr const char* KEY_RANGE_IDX    = "range_idx";
static constexpr const char* KEY_USE_MILES    = "use_miles";
static constexpr const char* KEY_SHOW_RWYS    = "show_rwys";
static constexpr const char* KEY_CLOCK_24H    = "clock_24h";
static constexpr const char* KEY_VIEW_MODE    = "view_mode";
static constexpr const char* KEY_SHOW_STARTUP = "show_startup";

// Defaults: Amsterdam / Schiphol, 10 km ring, km, runways on, 24h, normal.
static constexpr int32_t DEF_LAT_E7 = 523676000;
static constexpr int32_t DEF_LON_E7 =  49041000;

DeskradarClockPreferences::DeskradarClockPreferences()
    : BasePreferences(config) {
    std::memset(&config, 0, sizeof(config));
    config.radarLatE7 = DEF_LAT_E7;
    config.radarLonE7 = DEF_LON_E7;
    config.rangeIndex = 1;
    config.useMiles   = 0;
    config.showRunways = 1;
    config.clock24h    = 1;
    config.viewMode    = 0;
    config.showStartupAnimation = true;
}

void DeskradarClockPreferences::getPreferences() {
    BasePreferences::getPreferences();
    if (!openNvs(false)) return;

    readString(KEY_OWM_KEY,  config.owmApiKey, sizeof(config.owmApiKey));
    readString(KEY_OWM_CITY, config.owmCity,   sizeof(config.owmCity));
    readString(KEY_AIRPORT,  config.airport,   sizeof(config.airport));
    config.radarLatE7  = readInt(KEY_LAT_E7,    DEF_LAT_E7);
    config.radarLonE7  = readInt(KEY_LON_E7,    DEF_LON_E7);
    config.rangeIndex  = readInt(KEY_RANGE_IDX, 1);
    config.useMiles    = readInt(KEY_USE_MILES, 0);
    config.showRunways = readInt(KEY_SHOW_RWYS, 1);
    config.clock24h    = readInt(KEY_CLOCK_24H, 1);
    config.viewMode    = readInt(KEY_VIEW_MODE, 0);
    config.showStartupAnimation = readBool(KEY_SHOW_STARTUP, true);

    if (config.rangeIndex < 0 || config.rangeIndex > 3) config.rangeIndex = 1;
    if (config.viewMode  < 0 || config.viewMode  > 2)   config.viewMode  = 0;

    closeNvs();
}

void DeskradarClockPreferences::putPreferences() {
    BasePreferences::putPreferences();
    if (!openNvs(true)) return;

    writeString(KEY_OWM_KEY,  config.owmApiKey);
    writeString(KEY_OWM_CITY, config.owmCity);
    writeString(KEY_AIRPORT,  config.airport);
    writeInt(KEY_LAT_E7,    config.radarLatE7);
    writeInt(KEY_LON_E7,    config.radarLonE7);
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
    LOGDBG("Pref=%s: %d (e7)", KEY_LAT_E7, (int)config.radarLatE7);
    LOGDBG("Pref=%s: %d (e7)", KEY_LON_E7, (int)config.radarLonE7);
    LOGDBG("Pref=%s: %d",   KEY_RANGE_IDX, (int)config.rangeIndex);
    LOGDBG("Pref=%s: %d",   KEY_USE_MILES, (int)config.useMiles);
    LOGDBG("Pref=%s: %d",   KEY_SHOW_RWYS, (int)config.showRunways);
    LOGDBG("Pref=%s: %d",   KEY_CLOCK_24H, (int)config.clock24h);
    LOGDBG("Pref=%s: %d",   KEY_VIEW_MODE, (int)config.viewMode);
    LOGDBG("Pref=%s: %s",   KEY_SHOW_STARTUP,
           config.showStartupAnimation ? "yes" : "no");
}
