// deskradar_clock_app.h — the DeskradarClock application.
//
// Mirrors TemporalAnomalyClock's app class: inherits BaseNtpClockApp,
// owns a display driver + DisplayManager, supplies the IBaseClock /
// IWeatherClock implementations the engine wants. No external RTC —
// NTP-only, hasRtcTime() keeps the default false.
//
// The device alternates two faces (clock / radar) via ViewController;
// ADS-B traffic comes from AdsbManager (mirrors the engine's
// WeatherManager). Face rendering is stubbed for now — see
// disp_driver_gc9a01_deskradar.h.

#pragma once

#include "ESP32NTPClock.h"
#include "deskradar_clock_preferences.h"
#include "deskradar_clock_access_point_manager.h"
#include "disp_driver_gc9a01_deskradar.h"
#include "view_controller.h"
#include "adsb_manager.h"

#include <memory>

class DeskradarClockApp : public BaseNtpClockApp, public virtual IWeatherClock {
public:
    static DeskradarClockApp& getInstance();

    ~DeskradarClockApp() override;

    void setup() override;
    void loop() override;
    void setupHardware() override;

    // --- IBaseClock ------------------------------------------------------
    const char* getAppName()  const override { return APP_HOST_NAME; }
    const char* getSsid()     const override { return _appPrefs.config.ssid; }
    const char* getPassword() const override { return _appPrefs.config.password; }
    const char* getTimezone() const override { return _appPrefs.config.time_zone; }

    IDisplayDriver& getDisplay() override { return _display; }
    DisplayManager& getClock()   override { return *_displayManager; }

    bool isOkToRunScenes() const override;

    // Weather and ADS-B are polled continuously in loop(), not just at the
    // hourly NTP resync, so this app needs WiFi kept up rather than dropped
    // between syncs — override the prefs-backed default from BaseNtpClockApp.
    bool wifiDisconnectIdle() const override { return false; }

    // --- IWeatherClock -------------------------------------------------
    const char* getOwmApiKey() const override { return _appPrefs.config.owmApiKey; }
    const char* getOwmCity()   const override { return _appPrefs.config.owmCity; }

    void activateAccessPoint() override;
    void formatTime(char* txt, unsigned txt_size,
                    const char* format, time_t now) override;
    int64_t startupAnimMs() const override { return 4000; }

private:
    DeskradarClockApp();

    static constexpr const char* APP_HOST_NAME = "deskradar";

    DispDriverGc9a01Deskradar        _display;
    std::unique_ptr<DisplayManager>  _displayManager;

    DeskradarClockPreferences         _appPrefs;
    DeskradarClockAccessPointManager  _apManagerConcrete;
    WeatherManager                    _weatherManager;
    ViewController                    _view;
    std::unique_ptr<adsb::AdsbManager> _adsb;

    bool    _wasRunning = false;
    int64_t _lastLoopUs = 0;
};
