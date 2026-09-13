#include "deskradar_clock_access_point_manager.h"

#include <algorithm>
#include <cstring>

void DeskradarClockAccessPointManager::initializeFormFields() {
    BaseAccessPointManager::initializeFormFields();
    auto& cfg = static_cast<DeskradarClockPreferences&>(_prefs).config;

    // This app always needs continuous WiFi (weather + ADS-B polling in
    // loop()), so the WiFi-idle policy is hardcoded false in
    // DeskradarClockApp::wifiDisconnectIdle() rather than user-configurable.
    // Drop the base class's checkbox for it so the portal doesn't offer a
    // setting that's silently ignored.
    _formFields.erase(
        std::remove_if(_formFields.begin(), _formFields.end(),
            [](const FormField& f) { return std::strcmp(f.id, "wifiidle") == 0; }),
        _formFields.end());

    _formFields.push_back(FormField{
        "owm_key", "OpenWeatherMap API Key", true, VALIDATION_NONE,
        PREF_STRING, { .str_pref = cfg.owmApiKey }, nullptr, 0,
    });
    _formFields.push_back(FormField{
        "owm_city", "OWM City (e.g. Amsterdam,NL)", false, VALIDATION_NONE,
        PREF_STRING, { .str_pref = cfg.owmCity }, nullptr, 0,
    });
    _formFields.push_back(FormField{
        "airport", "Airport code shown on the board (ICAO, e.g. EHAM)", false,
        VALIDATION_NONE, PREF_STRING, { .str_pref = cfg.airport }, nullptr, 0,
    });
    _formFields.push_back(FormField{
        "lat", "Radar centre latitude (decimal degrees, e.g. 52.3676)",
        false, VALIDATION_NONE, PREF_STRING,
        { .str_pref = cfg.latitude }, nullptr, 0,
    });
    _formFields.push_back(FormField{
        "lon", "Radar centre longitude (decimal degrees, e.g. 4.9041)",
        false, VALIDATION_NONE, PREF_STRING,
        { .str_pref = cfg.longitude }, nullptr, 0,
    });
    _formFields.push_back(FormField{
        "range_idx", "Range preset: 0=5km 1=10km 2=15km 3=25km",
        false, VALIDATION_INTEGER, PREF_INT,
        { .int_pref = &cfg.rangeIndex }, nullptr, 0,
    });
    _formFields.push_back(FormField{
        "use_miles", "Units: 0 = km / degC, 1 = miles / degF",
        false, VALIDATION_INTEGER, PREF_INT,
        { .int_pref = &cfg.useMiles }, nullptr, 0,
    });
    _formFields.push_back(FormField{
        "show_rwys", "Show airport runways: 0 / 1",
        false, VALIDATION_INTEGER, PREF_INT,
        { .int_pref = &cfg.showRunways }, nullptr, 0,
    });
    _formFields.push_back(FormField{
        "clock_24h", "24-hour clock: 0 = 12h, 1 = 24h",
        false, VALIDATION_INTEGER, PREF_INT,
        { .int_pref = &cfg.clock24h }, nullptr, 0,
    });
    _formFields.push_back(FormField{
        "view_mode", "View: 0 = normal (clock+radar), 1 = clock only, 2 = radar only",
        false, VALIDATION_INTEGER, PREF_INT,
        { .int_pref = &cfg.viewMode }, nullptr, 0,
    });
    _formFields.push_back(FormField{
        "show_startup", "Show Startup Animation", false, VALIDATION_NONE,
        PREF_BOOL, { .bool_pref = &cfg.showStartupAnimation }, nullptr, 0,
    });
}
