#include "deskradar_clock_app.h"
#include "version.h"
#include "radar_range.h"
#include "radar_math.h"

#include "esp_app_desc.h"
#include "esp_timer.h"
#include "esp_system.h"
#include "esp_heap_caps.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <cstdio>
#include <cstring>
#include <ctime>

static ViewMode mapViewMode(int32_t v) {
    switch (v) {
        case 1:  return ViewMode::CLOCK;
        case 2:  return ViewMode::RADAR;
        default: return ViewMode::NORMAL;
    }
}

DeskradarClockApp& DeskradarClockApp::getInstance() {
    static DeskradarClockApp instance;
    return instance;
}

DeskradarClockApp::~DeskradarClockApp() = default;

DeskradarClockApp::DeskradarClockApp()
    : _appPrefs(),
      _apManagerConcrete(_appPrefs),
      _weatherManager(*this),
      _view(ViewMode::NORMAL) {
    _displayManager = std::make_unique<DisplayManager>(_display);
    _prefs     = &_appPrefs;
    _apManager = &_apManagerConcrete;

    _adsb = std::make_unique<adsb::AdsbManager>(
        [this]  { return isOkToRunScenes(); },
        [this]  { return _appPrefs.lat(); },
        [this]  { return _appPrefs.lon(); },
        []      { return radar::fetchRadiusKm(); },
        []      { return false; });
}

void DeskradarClockApp::setupHardware() {
    auto& cfg = _appPrefs.config;

    radar::radarMathSetCenter(_appPrefs.lat(), _appPrefs.lon());
    radar::rangeSetState(cfg.rangeIndex, cfg.useMiles != 0);
    _view.setMode(mapViewMode(cfg.viewMode));

    _display.setLocation(_appPrefs.lat(), _appPrefs.lon());
    _display.setAirport(cfg.airport);
    _display.setRange(cfg.rangeIndex);
    _display.setUnits(cfg.useMiles != 0);
    _display.set24h(cfg.clock24h != 0);
    _display.setVersionTag(esp_app_get_description()->version);

    _displayManager->begin();
    _adsb->start();   // fetch task — needs more stack than the app loop has

    if (cfg.showStartupAnimation) {
        char splash[48];
        char yearBuf[5];
        snprintf(yearBuf, sizeof(yearBuf), "%.4s", APP_DATE);
        snprintf(splash, sizeof(splash), "%s\n%s\n%s", APP_NAME, APP_AUTHOR, yearBuf);
        _displayManager->setAnimation(std::make_unique<StaticTextAnimation>(splash));
    }

    _lastLoopUs = esp_timer_get_time();
}

void DeskradarClockApp::setup() {
    BaseNtpClockApp::setup();
    if (_sceneManager) _sceneManager->setup(nullptr, 0);
    LOGINF("%s ready", APP_NAME);
}

void DeskradarClockApp::loop() {
    BaseNtpClockApp::loop();

    const int64_t nowUs = esp_timer_get_time();
    const uint32_t dtMs = (uint32_t)((nowUs - _lastLoopUs) / 1000);
    _lastLoopUs = nowUs;

    _weatherManager.update();
    WeatherData w = _weatherManager.getWeatherData();
    _display.setWeather(w.tempF, w.humidity, w.valid);

    // The ADS-B fetch runs on its own task (AdsbManager::start()); here we
    // just pull the latest snapshot. `s_buf` is static — loop() is
    // single-threaded (AppTask) and a 3 KB array on the stack alongside
    // the weather TLS handshake was overflowing it.
    {
        static adsb::Aircraft s_buf[adsb::kMaxAircraft];
        size_t n = _adsb->snapshot(s_buf, adsb::kMaxAircraft);
        _display.setAircraft(s_buf, n);
    }

    const bool running =
        _fsmManager && _fsmManager->isInState("RUNNING_NORMAL");
    if (running != _wasRunning) {
        _wasRunning = running;
        _display.showClockFace(running);
        if (running) {
            _display.showView(_view.active());
            LOGINF("RUNNING_NORMAL: free heap %u, min free %u, largest block %u",
                   (unsigned)esp_get_free_heap_size(),
                   (unsigned)esp_get_minimum_free_heap_size(),
                   (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT));
        }
    }
    if (running && _view.update(dtMs)) {
        _display.showView(_view.active());
    }
}

bool DeskradarClockApp::isOkToRunScenes() const {
    return _fsmManager && _fsmManager->isInState("RUNNING_NORMAL");
}

void DeskradarClockApp::formatTime(char* txt, unsigned txt_size,
                                    const char* format, time_t now) {
    struct tm ti;
    localtime_r(&now, &ti);
    strftime(txt, txt_size, format, &ti);
}

static constexpr int64_t kApNoClientTimeoutUs = 5 * 60 * 1000000LL;

void DeskradarClockApp::activateAccessPoint() {
    _apManagerConcrete.setup(APP_HOST_NAME);

    char waiting[48];
    snprintf(waiting, sizeof(waiting), "JOIN WIFI:\n%s", APP_HOST_NAME);
    _displayManager->setAnimation(std::make_unique<StaticTextAnimation>(waiting));

    bool shownConnected = false;
    int64_t startUs = esp_timer_get_time();
    while (true) {
        if (!shownConnected && _apManagerConcrete.isClientConnected()) {
            shownConnected = true;
            _displayManager->setAnimation(std::make_unique<StaticTextAnimation>(
                "OPEN IN BROWSER:\nhttp://192.168.4.1"));
        }
        if (!shownConnected &&
            esp_timer_get_time() - startUs > kApNoClientTimeoutUs) {
            LOGINF("AP mode timed out with no client; rebooting");
            esp_restart();
        }
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}
