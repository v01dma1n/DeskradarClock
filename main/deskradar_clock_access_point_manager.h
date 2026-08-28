// deskradar_clock_access_point_manager.h — adds app rows to the portal.
//
// Adds: OpenWeatherMap key + city, airport code, radar centre lat/lon
// (deg x 1e7), range preset, units, runway overlay, 24-hour clock, view
// mode. Mirrors TemporalAnomalyClock's AP manager.

#pragma once

#include "ESP32NTPClock.h"
#include "deskradar_clock_preferences.h"

class DeskradarClockAccessPointManager : public BaseAccessPointManager {
public:
    explicit DeskradarClockAccessPointManager(DeskradarClockPreferences& prefs)
        : BaseAccessPointManager(prefs) {}

protected:
    void initializeFormFields() override;
};
