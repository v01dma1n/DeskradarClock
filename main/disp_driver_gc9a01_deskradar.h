// disp_driver_gc9a01_deskradar.h — GC9A01 round LCD driver for DeskradarClock.
//
// App-local (unlike TemporalAnomalyClock's, which lives in the shared
// ESP32NTPClockDrivers2/gc9a01 component). The panel + LVGL bring-up in
// begin() is copied from that component; the face rendering is Deskradar's
// own: a flip-dot clock and an ADS-B radar on two LVGL screens, crossfaded
// with lv_scr_load_anim.
//
// SCAFFOLD STATE (2026-08-28): begin() brings up the panel, the
// IDisplayDriver text bridge feeds the engine's boot/WiFi/NTP status onto
// a boot-screen label, showView() crossfades between the (placeholder)
// clock and radar screens, and the seconds ring ticks on both. The two
// face renderers — buildClockFace() / buildRadarFace() — are STUBS with
// TODO blocks; see disp_driver_gc9a01_deskradar.cpp.
//
// All cross-task work is funnelled through one LVGL timer (_uiTimer):
// setters below only write plain members + dirty flags, so they need no
// lvgl_port lock.

#pragma once

#include "i_display_driver.h"
#include "view_controller.h"
#include "adsb_manager.h"
#include "radar_face.h"

#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "lvgl.h"

#include <cstdint>
#include <vector>

class DispDriverGc9a01Deskradar : public IDisplayDriver {
public:
    DispDriverGc9a01Deskradar();

    // --- IDisplayDriver ---------------------------------------------------
    void begin() override;
    int  getDisplaySize() override { return kStatusCells; }
    void setBrightness(uint8_t level) override;
    void clear() override;
    void setChar(int position, char character, bool dot = false) override;
    void setSegments(int /*position*/, uint16_t /*mask*/) override {}
    void setDot(int /*position*/, bool /*on*/) override {}
    unsigned long mapAsciiToSegment(char ascii_char, bool /*dot*/) override {
        return (unsigned long)(uint8_t)ascii_char;
    }
    void setBuffer(const std::vector<unsigned long>& newBuffer) override;
    void writeDisplay() override;
    bool needsContinuousUpdate() const override { return false; }
    void getFrameData(unsigned long* buffer) override;

    // --- Deskradar face control -----------------------------------------
    // The engine calls this on entering/leaving RUNNING_NORMAL.
    void showClockFace(bool show);
    // Crossfade to a specific view (called from the app's ViewController).
    void showView(View v);

    // Data fed in from the app loop() (plain writes, no lock needed).
    void setAircraft(const adsb::Aircraft* list, size_t count);
    void setWeather(float tempF, int humidity, bool valid);
    void setLocation(double lat, double lon) { _lat = lat; _lon = lon; }
    void setAirport(const char* icao);
    void setRange(int index) { _rangeIdx = index; _radarDirty = true; _radar.markGeoDirty(); }
    void setUnits(bool useMiles) {
        _useMiles = useMiles; _radarDirty = _clockDirty = true; _radar.markGeoDirty();
    }
    void markGeoDirty() { _radar.markGeoDirty(); _radarDirty = true; }
    void set24h(bool on) { _clock24h = on; _clockDirty = true; }

    void setVersionTag(const char* text);

private:
    static constexpr int kStatusCells = 40;

    void buildBootScreen();
    void buildClockScreen();   // TODO: flip-dot face
    void buildRadarScreen();   // TODO: real radar draw
    void buildSecondsRing(lv_obj_t* screen, lv_obj_t** dots);
    static void uiTimerCb(lv_timer_t* t);
    void onUiTick();

    // --- panel / lvgl ---
    esp_lcd_panel_io_handle_t _ioHandle = nullptr;
    esp_lcd_panel_handle_t    _panelHandle = nullptr;
    lv_timer_t* _uiTimer = nullptr;
    bool _began = false;

    RadarFace _radar;

    // --- screens ---
    lv_obj_t* _bootScreen  = nullptr;
    lv_obj_t* _clockScreen = nullptr;
    lv_obj_t* _radarScreen = nullptr;
    lv_obj_t* _statusLabel  = nullptr;
    lv_obj_t* _versionLabel = nullptr;

    // Placeholder face widgets (scaffold).
    lv_obj_t* _clockTimeLabel  = nullptr;
    lv_obj_t* _clockInfoLabel  = nullptr;
    lv_obj_t* _clockHeadLabel  = nullptr;
    lv_obj_t* _clockFootLabel  = nullptr;
    lv_obj_t* _clockSecDots[60] = {};
    lv_obj_t* _radarSecDots[60] = {};

    // --- state written by setters ---
    char  _statusBuf[kStatusCells + 1] = {};
    char  _versionTag[32] = {};
    bool  _statusDirty = true;

    adsb::Aircraft _aircraft[adsb::kMaxAircraft];
    size_t _acCount = 0;

    float _tempF = 0;
    int   _humidity = 0;
    bool  _wxValid = false;

    double _lat = 0, _lon = 0;
    char   _airport[16] = {};
    int    _rangeIdx = 1;
    bool   _useMiles = false;
    bool   _clock24h = true;

    View _view = View::CLOCK;
    View _pendingView = View::CLOCK;
    bool _viewDirty = false;
    bool _showingFace = false;

    bool _clockDirty = true;
    bool _radarDirty = true;

    uint32_t _infoFieldIdx = 0;
    int64_t  _infoFieldSinceMs = 0;
    int      _lastSec = -1;
    int      _lastMin = -1;

    void paintSecondsRing(int sec);
};
