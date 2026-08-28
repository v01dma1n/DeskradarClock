#include "deskradar_clock_access_point_manager.h"

void DeskradarClockAccessPointManager::initializeFormFields() {
    BaseAccessPointManager::initializeFormFields();
    auto& cfg = static_cast<DeskradarClockPreferences&>(_prefs).config;

    _formFields.push_back(FormField{
        "owm_key", "OpenWeatherMap API Key", true, VALIDATION_NONE,
        PREF_STRING, { .str_pref = cfg.owmApiKey }, nullptr, 0,
    });
    _formFields.push_back(FormField{
        "owm_city", "OWM City (e.g. South Plainfield,NJ,US)", false, VALIDATION_NONE,
        PREF_STRING, { .str_pref = cfg.owmCity }, nullptr, 0,
    });
    _formFields.push_back(FormField{
        "airport", "Airport code shown on the board (ICAO, e.g. KEWR)", false,
        VALIDATION_NONE, PREF_STRING, { .str_pref = cfg.airport }, nullptr, 0,
    });
    _formFields.push_back(FormField{
        "lat_e7", "Radar centre latitude x 1e7 (e.g. 40579800 = 40.5798)",
        false, VALIDATION_INTEGER, PREF_INT,
        { .int_pref = &cfg.radarLatE7 }, nullptr, 0,
    });
    _formFields.push_back(FormField{
        "lon_e7", "Radar centre longitude x 1e7 (e.g. -744116000 = -74.4116)",
        false, VALIDATION_INTEGER, PREF_INT,
        { .int_pref = &cfg.radarLonE7 }, nullptr, 0,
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
