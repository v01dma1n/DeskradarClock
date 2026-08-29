#include "disp_driver_gc9a01_deskradar.h"

#include "radar_theme.h"
#include "clock_theme.h"
#include "radar_range.h"
#include "radar_math.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_log.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_gc9a01.h"
#include "esp_lvgl_port.h"
#include "esp_timer.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>

static const char* TAG = "disp_deskradar";

// ---- JCZN "ESP32-2424S012"-style board (same as TemporalAnomalyClock).
// TODO: make these constructor args before a second physical board.
namespace {
constexpr spi_host_device_t LCD_SPI_HOST = SPI2_HOST;
constexpr gpio_num_t PIN_SCLK = GPIO_NUM_6;
constexpr gpio_num_t PIN_MOSI = GPIO_NUM_7;
constexpr gpio_num_t PIN_CS   = GPIO_NUM_10;
constexpr gpio_num_t PIN_DC   = GPIO_NUM_2;
constexpr gpio_num_t PIN_RST  = GPIO_NUM_NC;   // no dedicated reset on this board
constexpr gpio_num_t PIN_BL   = GPIO_NUM_3;
constexpr int LCD_H_RES = 240;
constexpr int LCD_V_RES = 240;
constexpr int LCD_SPI_CLOCK_HZ = 40 * 1000 * 1000;

lv_color_t hex(uint32_t rgb) { return lv_color_hex(rgb); }

}  // namespace

DispDriverGc9a01Deskradar::DispDriverGc9a01Deskradar() {
    std::memset(_statusBuf, 0, sizeof(_statusBuf));
}

void DispDriverGc9a01Deskradar::setVersionTag(const char* text) {
    if (!text) return;
    std::strncpy(_versionTag, text, sizeof(_versionTag) - 1);
    _versionTag[sizeof(_versionTag) - 1] = '\0';
}

// --- Panel + LVGL bring-up (copied from the gc9a01 shared component) --------

void DispDriverGc9a01Deskradar::begin() {
    if (_began) return;

    gpio_config_t bl_cfg = {};
    bl_cfg.pin_bit_mask = 1ULL << PIN_BL;
    bl_cfg.mode = GPIO_MODE_OUTPUT;
    ESP_ERROR_CHECK(gpio_config(&bl_cfg));
    gpio_set_level(PIN_BL, 1);

    spi_bus_config_t buscfg = {};
    buscfg.sclk_io_num = PIN_SCLK;
    buscfg.mosi_io_num = PIN_MOSI;
    buscfg.miso_io_num = GPIO_NUM_NC;
    buscfg.quadwp_io_num = -1;
    buscfg.quadhd_io_num = -1;
    buscfg.max_transfer_sz = LCD_H_RES * 40 * (int)sizeof(uint16_t);
    ESP_ERROR_CHECK(spi_bus_initialize(LCD_SPI_HOST, &buscfg, SPI_DMA_CH_AUTO));

    esp_lcd_panel_io_spi_config_t io_config =
        GC9A01_PANEL_IO_SPI_CONFIG(PIN_CS, PIN_DC, nullptr, nullptr);
    io_config.pclk_hz = LCD_SPI_CLOCK_HZ;
    io_config.lcd_cmd_bits = 8;
    io_config.lcd_param_bits = 8;
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi(
        (esp_lcd_spi_bus_handle_t)LCD_SPI_HOST, &io_config, &_ioHandle));

    esp_lcd_panel_dev_config_t panel_config = {};
    panel_config.reset_gpio_num = PIN_RST;
    panel_config.rgb_ele_order = LCD_RGB_ELEMENT_ORDER_BGR;  // GC9A01 module, confirmed on the test board
    panel_config.bits_per_pixel = 16;
    ESP_ERROR_CHECK(esp_lcd_new_panel_gc9a01(_ioHandle, &panel_config, &_panelHandle));

    ESP_ERROR_CHECK(esp_lcd_panel_reset(_panelHandle));
    ESP_ERROR_CHECK(esp_lcd_panel_init(_panelHandle));
    ESP_ERROR_CHECK(esp_lcd_panel_invert_color(_panelHandle, true));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(_panelHandle, true));

    const lvgl_port_cfg_t lvgl_cfg = ESP_LVGL_PORT_INIT_CONFIG();
    ESP_ERROR_CHECK(lvgl_port_init(&lvgl_cfg));

    lvgl_port_display_cfg_t disp_cfg = {};
    disp_cfg.io_handle = _ioHandle;
    disp_cfg.panel_handle = _panelHandle;
    // Single 240x30 partial buffer (~14 KB) rather than a double 240x40
    // (~38 KB) — heap is tight once both faces are built, and the TLS
    // handshake to adsb.fi needs a contiguous block. More flush
    // round-trips is an acceptable trade at these redraw cadences.
    disp_cfg.buffer_size = LCD_H_RES * 30;
    disp_cfg.double_buffer = false;
    disp_cfg.hres = LCD_H_RES;
    disp_cfg.vres = LCD_V_RES;
    disp_cfg.monochrome = false;
    disp_cfg.color_format = LV_COLOR_FORMAT_RGB565;
    // Must be set here, not via a separate esp_lcd_panel_mirror() call —
    // lvgl_port_add_disp() re-applies orientation from this struct. The
    // JCZN board TemporalAnomalyClock uses needs mirror_x = true (only a
    // true power-cycle, not an EN reset, is a valid test on RST-less
    // GC9A01 boards). Re-verify on this unit's first cold boot.
    disp_cfg.rotation.mirror_x = true;
    disp_cfg.flags.buff_dma = true;
    disp_cfg.flags.swap_bytes = true;
    lvgl_port_add_disp(&disp_cfg);

    lvgl_port_lock(0);
    buildBootScreen();
    buildClockScreen();
    buildRadarScreen();
    lv_scr_load(_bootScreen);
    lvgl_port_unlock();

    _uiTimer = lv_timer_create(uiTimerCb, 100, this);
    _began = true;
    ESP_LOGI(TAG, "panel up");
}

// --- UI construction -------------------------------------------------------

void DispDriverGc9a01Deskradar::buildBootScreen() {
    _bootScreen = lv_obj_create(nullptr);
    lv_obj_set_style_bg_color(_bootScreen, lv_color_black(), 0);

    _statusLabel = lv_label_create(_bootScreen);
    lv_obj_set_width(_statusLabel, 220);
    lv_obj_set_style_text_align(_statusLabel, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(_statusLabel, lv_color_white(), 0);
    lv_obj_set_style_text_font(_statusLabel, &lv_font_montserrat_18, 0);
    lv_label_set_long_mode(_statusLabel, LV_LABEL_LONG_WRAP);
    lv_label_set_text(_statusLabel, "");
    lv_obj_align(_statusLabel, LV_ALIGN_CENTER, 0, 0);

    _versionLabel = lv_label_create(_bootScreen);
    lv_obj_set_style_text_color(_versionLabel, lv_color_hex(0x606060), 0);
    lv_obj_set_style_text_font(_versionLabel, &lv_font_montserrat_12, 0);
    lv_label_set_text(_versionLabel, "");
    lv_obj_align(_versionLabel, LV_ALIGN_BOTTOM_MID, 0, -18);
}

// Seconds ring: 60 dots, but ONE object per screen with a custom
// LV_EVENT_DRAW_MAIN callback rather than 60 lv_obj dots each (that cost
// ~20 KB of heap across both screens — the difference between the adsb.fi
// TLS handshake fitting or not). paintSecondsRing() invalidates only the
// 1-2 dot areas that change each second, so the draw stays cheap.
namespace {
void secDotArea(int i, lv_area_t* a) {
    const float ang = (-90.0f + i * 6.0f) * 0.01745329252f;
    const int x = radar::kCenterX + (int)lroundf(cosf(ang) * clockface::kSecondsRingRadius);
    const int y = radar::kCenterY + (int)lroundf(sinf(ang) * clockface::kSecondsRingRadius);
    const int r = (int)lroundf(clockface::kSecondsDotRadius) + 1;
    a->x1 = x - r; a->y1 = y - r; a->x2 = x + r; a->y2 = y + r;
}
}  // namespace

void DispDriverGc9a01Deskradar::secRingDrawCb(lv_event_t* e) {
    auto* self = static_cast<DispDriverGc9a01Deskradar*>(lv_event_get_user_data(e));
    lv_layer_t* layer = lv_event_get_layer(e);
    const int sec = self->_lastSec < 0 ? 0 : self->_lastSec;

    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.radius = LV_RADIUS_CIRCLE;
    dsc.bg_opa = LV_OPA_COVER;

    for (int i = 0; i < clockface::kSecondsDotCount; ++i) {
        lv_area_t a;
        secDotArea(i, &a);
        uint32_t c = (i < sec) ? clockface::kSecondsLit
                   : (i == sec) ? clockface::kSecondsHead : clockface::kSecondsDim;
        dsc.bg_color = lv_color_hex(c);
        lv_draw_rect(layer, &dsc, &a);
    }
}

lv_obj_t* DispDriverGc9a01Deskradar::buildSecondsRing(lv_obj_t* screen) {
    lv_obj_t* o = lv_obj_create(screen);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, radar::kSize, radar::kSize);
    lv_obj_set_pos(o, 0, 0);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(o, secRingDrawCb, LV_EVENT_DRAW_MAIN, this);
    return o;
}

// The flip-dot clock view lives in FlipBoard (flip_board.cpp), ported
// from the desktop prototype's flip_board.py. The seconds ring is added
// on top, shared with the radar view.
void DispDriverGc9a01Deskradar::buildClockScreen() {
    _clockScreen = lv_obj_create(nullptr);
    _flip.build(_clockScreen);
    _clockSecRing = buildSecondsRing(_clockScreen);
}

// The radar view: static grid + pooled aircraft/runway objects live in
// RadarFace (radar_face.cpp, ported from
// .reference/ESP32-Plane-Radar/src/ui/radar_display.cpp). The seconds
// ring is added on top for continuity with the clock face.
void DispDriverGc9a01Deskradar::buildRadarScreen() {
    _radarScreen = lv_obj_create(nullptr);
    _radar.build(_radarScreen);
    _radarSecRing = buildSecondsRing(_radarScreen);
}

// --- IDisplayDriver text bridge ------------------------------------------

void DispDriverGc9a01Deskradar::setBrightness(uint8_t /*level*/) {}

void DispDriverGc9a01Deskradar::clear() {
    std::memset(_statusBuf, ' ', kStatusCells);
    _statusBuf[kStatusCells] = '\0';
    _statusDirty = true;
}

void DispDriverGc9a01Deskradar::setChar(int position, char character, bool /*dot*/) {
    if (position < 0 || position >= kStatusCells) return;
    _statusBuf[position] = character;
    _statusDirty = true;
}

void DispDriverGc9a01Deskradar::setBuffer(const std::vector<unsigned long>& buf) {
    for (int i = 0; i < kStatusCells && i < (int)buf.size(); ++i)
        _statusBuf[i] = (char)(buf[i] & 0xFF);
    _statusBuf[kStatusCells] = '\0';
    _statusDirty = true;
}

void DispDriverGc9a01Deskradar::writeDisplay() {
    _statusDirty = true;  // the LVGL timer does the actual label update
}

void DispDriverGc9a01Deskradar::getFrameData(unsigned long* buffer) {
    for (int i = 0; i < kStatusCells; ++i)
        buffer[i] = (unsigned long)(uint8_t)_statusBuf[i];
}

// --- face control -------------------------------------------------------

void DispDriverGc9a01Deskradar::showClockFace(bool show) {
    _showingFace = show;
    if (show) showView(_view);
}

void DispDriverGc9a01Deskradar::showView(View v) {
    _pendingView = v;
    _viewDirty = true;
}

void DispDriverGc9a01Deskradar::setAircraft(const adsb::Aircraft* list, size_t count) {
    if (count > adsb::kMaxAircraft) count = adsb::kMaxAircraft;
    // Called from AppTask (prio 5); onUiTick reads _aircraft/_acCount from the
    // LVGL/DisplayTask (prio 4). Same core, so freezing the scheduler for the
    // copy is enough to stop a mid-copy preempt from tearing the array. The
    // memcpy is a few KB — microseconds — so the freeze is cheap.
    vTaskSuspendAll();
    memcpy(_aircraft, list, count * sizeof(adsb::Aircraft));
    _acCount = count;
    _radarDirty = true;
    xTaskResumeAll();
}

void DispDriverGc9a01Deskradar::setWeather(float tempF, int humidity, bool valid) {
    _tempF = tempF;
    _humidity = humidity;
    _wxValid = valid;

}

void DispDriverGc9a01Deskradar::setAirport(const char* icao) {
    if (!icao) return;
    std::strncpy(_airport, icao, sizeof(_airport) - 1);
    _airport[sizeof(_airport) - 1] = '\0';

}

// --- the one LVGL-context worker ---------------------------------------

void DispDriverGc9a01Deskradar::uiTimerCb(lv_timer_t* t) {
    static_cast<DispDriverGc9a01Deskradar*>(lv_timer_get_user_data(t))->onUiTick();
}

void DispDriverGc9a01Deskradar::paintSecondsRing(int sec) {
    auto inval = [&](int i) {
        lv_area_t a;
        secDotArea(i, &a);
        if (_clockSecRing) lv_obj_invalidate_area(_clockSecRing, &a);
        if (_radarSecRing) lv_obj_invalidate_area(_radarSecRing, &a);
    };
    if (_lastSec < 0 || sec < _lastSec) {          // first paint / minute wrap
        if (_clockSecRing) lv_obj_invalidate(_clockSecRing);
        if (_radarSecRing) lv_obj_invalidate(_radarSecRing);
        return;
    }
    for (int i = _lastSec; i <= sec; ++i) inval(i);
}

void DispDriverGc9a01Deskradar::onUiTick() {
    // boot / status text
    if (_statusDirty && _statusLabel) {
        lv_label_set_text(_statusLabel, _statusBuf);
        _statusDirty = false;
    }
    if (_versionLabel && _versionTag[0] &&
        strcmp(lv_label_get_text(_versionLabel), _versionTag) != 0) {
        lv_label_set_text(_versionLabel, _versionTag);
    }

    // view crossfade
    if (_viewDirty) {
        _viewDirty = false;
        _view = _pendingView;
        lv_obj_t* target = (_view == View::RADAR) ? _radarScreen : _clockScreen;
        if (lv_scr_act() != target) {
            lv_scr_load_anim(target, LV_SCR_LOAD_ANIM_FADE_ON,
                             clockface::kViewTransitionMs, 0, false);
        }
    }

    if (!_showingFace) return;

    time_t now = time(nullptr);
    struct tm tmv;
    localtime_r(&now, &tmv);
    const int sec = tmv.tm_sec;

    // Seconds ring — only recolour the dots that actually change (2 per
    // second normally, all 60 once a minute on the wrap). Recolouring all
    // 60 every tick would invalidate a near-full-screen ring 10x/s — the
    // "animated full-face redraw shows a wave" trap from the round-display
    // lessons.
    if (sec != _lastSec) {
        paintSecondsRing(sec);
        _lastSec = sec;
    }

    // --- clock face ---
    _flip.update(_clock24h, !_useMiles, _airport, _tempF, _humidity, _wxValid,
                 (uint32_t)_acCount);

    // --- radar face ---
    if (_radarDirty) {
        // Copy the shared array out under the same scheduler freeze setAircraft
        // uses, then run the (millisecond-scale, LVGL-touching) layout on the
        // local copy — never with the scheduler suspended.
        static adsb::Aircraft acSnap[adsb::kMaxAircraft];  // .bss, ~3 KB
        size_t n;
        vTaskSuspendAll();
        n = _acCount;
        memcpy(acSnap, _aircraft, n * sizeof(adsb::Aircraft));
        _radarDirty = false;
        xTaskResumeAll();
        _radar.update(acSnap, n);
    }
}
