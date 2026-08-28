#include "disp_driver_gc9a01_deskradar.h"

#include "radar_theme.h"
#include "clock_theme.h"
#include "radar_range.h"
#include "radar_math.h"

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
    disp_cfg.buffer_size = LCD_H_RES * 40;
    disp_cfg.double_buffer = true;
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

void DispDriverGc9a01Deskradar::buildSecondsRing(lv_obj_t* screen, lv_obj_t** dots) {
    for (int i = 0; i < clockface::kSecondsDotCount; ++i) {
        const float ang = (-90.0f + i * 6.0f) * 0.01745329252f;
        const int x = radar::kCenterX + (int)lroundf(cosf(ang) * clockface::kSecondsRingRadius);
        const int y = radar::kCenterY + (int)lroundf(sinf(ang) * clockface::kSecondsRingRadius);
        lv_obj_t* d = lv_obj_create(screen);
        lv_obj_remove_style_all(d);
        const int r = (int)lroundf(clockface::kSecondsDotRadius * 2.0f);
        lv_obj_set_size(d, r, r);
        lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(d, hex(clockface::kSecondsDim), 0);
        lv_obj_set_pos(d, x - r / 2, y - r / 2);
        dots[i] = d;
    }
}

// TODO(face): port flip_board.py — 5x7 dot-matrix HH:MM (one lv_canvas per
// row, redrawn on minute change with a left-to-right wipe over
// kFlipRippleMs), header/footer labels, info-row rotation
// (TEMP/HUMID/DATE/PLANES). For now: a plain label clock so the screen
// isn't blank and the crossfade is testable.
void DispDriverGc9a01Deskradar::buildClockScreen() {
    _clockScreen = lv_obj_create(nullptr);
    lv_obj_set_style_bg_color(_clockScreen, hex(clockface::kBoardBg), 0);

    _clockHeadLabel = lv_label_create(_clockScreen);
    lv_obj_set_style_text_color(_clockHeadLabel, hex(clockface::kHeaderColor), 0);
    lv_obj_set_style_text_font(_clockHeadLabel, &lv_font_montserrat_12, 0);
    lv_label_set_text(_clockHeadLabel, "LOCAL TIME");
    lv_obj_align(_clockHeadLabel, LV_ALIGN_TOP_MID, 0, clockface::kHeaderY);

    _clockTimeLabel = lv_label_create(_clockScreen);
    lv_obj_set_style_text_color(_clockTimeLabel, hex(clockface::kDotLit), 0);
    lv_obj_set_style_text_font(_clockTimeLabel, &lv_font_montserrat_18, 0);
    lv_label_set_text(_clockTimeLabel, "--:--");
    lv_obj_align(_clockTimeLabel, LV_ALIGN_CENTER, 0, -12);

    _clockInfoLabel = lv_label_create(_clockScreen);
    lv_obj_set_style_text_color(_clockInfoLabel, hex(clockface::kDotLit), 0);
    lv_obj_set_style_text_font(_clockInfoLabel, &lv_font_montserrat_12, 0);
    lv_label_set_text(_clockInfoLabel, "");
    lv_obj_align(_clockInfoLabel, LV_ALIGN_CENTER, 0, 24);

    _clockFootLabel = lv_label_create(_clockScreen);
    lv_obj_set_style_text_color(_clockFootLabel, hex(clockface::kFooterColor), 0);
    lv_obj_set_style_text_font(_clockFootLabel, &lv_font_montserrat_12, 0);
    lv_label_set_text(_clockFootLabel, "");
    lv_obj_align(_clockFootLabel, LV_ALIGN_BOTTOM_MID, 0, -clockface::kFooterY + radar::kSize);

    buildSecondsRing(_clockScreen, _clockSecDots);
}

// TODO(face): port radar_display.cpp from .reference/ — grid as a
// generated 240x240 RGB565 background image (scripts/gen_radar_bg.py),
// pooled lv_line heading triangles + lv_line speed vectors + lv_label tags
// for <= kMaxAircraft, runway_overlay.cpp lines from large_airports_data,
// beyond-ring rim dots. For now: rings + N/S/E/W + a count label.
void DispDriverGc9a01Deskradar::buildRadarScreen() {
    _radarScreen = lv_obj_create(nullptr);
    lv_obj_set_style_bg_color(_radarScreen, hex(radar::kColorBackground), 0);

    for (int i = 1; i <= radar::kRingCount; ++i) {
        const int rr = (radar::kGridOuterRadius * i) / radar::kRingCount;
        lv_obj_t* ring = lv_obj_create(_radarScreen);
        lv_obj_remove_style_all(ring);
        lv_obj_set_size(ring, rr * 2, rr * 2);
        lv_obj_set_style_radius(ring, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_border_width(ring, 1, 0);
        lv_obj_set_style_border_color(ring, hex(radar::kColorGrid), 0);
        lv_obj_set_style_bg_opa(ring, LV_OPA_TRANSP, 0);
        lv_obj_align(ring, LV_ALIGN_CENTER, 0, 0);
    }
    const char* card[4] = {"N", "S", "E", "W"};
    const lv_align_t al[4] = {LV_ALIGN_TOP_MID, LV_ALIGN_BOTTOM_MID,
                              LV_ALIGN_RIGHT_MID, LV_ALIGN_LEFT_MID};
    for (int i = 0; i < 4; ++i) {
        lv_obj_t* l = lv_label_create(_radarScreen);
        lv_obj_set_style_text_color(l, lv_color_white(), 0);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_12, 0);
        lv_label_set_text(l, card[i]);
        lv_obj_align(l, al[i], 0, 0);
    }
    _radarInfoLabel = lv_label_create(_radarScreen);
    lv_obj_set_style_text_color(_radarInfoLabel, hex(radar::kColorGrid), 0);
    lv_obj_set_style_text_font(_radarInfoLabel, &lv_font_montserrat_12, 0);
    lv_label_set_text(_radarInfoLabel, "");
    lv_obj_align(_radarInfoLabel, LV_ALIGN_CENTER, 0, 40);

    buildSecondsRing(_radarScreen, _radarSecDots);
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
    memcpy(_aircraft, list, count * sizeof(adsb::Aircraft));
    _acCount = count;
    _radarDirty = true;
}

void DispDriverGc9a01Deskradar::setWeather(float tempF, int humidity, bool valid) {
    _tempF = tempF;
    _humidity = humidity;
    _wxValid = valid;
    _clockDirty = true;
}

void DispDriverGc9a01Deskradar::setAirport(const char* icao) {
    if (!icao) return;
    std::strncpy(_airport, icao, sizeof(_airport) - 1);
    _airport[sizeof(_airport) - 1] = '\0';
    _clockDirty = true;
}

// --- the one LVGL-context worker ---------------------------------------

void DispDriverGc9a01Deskradar::uiTimerCb(lv_timer_t* t) {
    static_cast<DispDriverGc9a01Deskradar*>(lv_timer_get_user_data(t))->onUiTick();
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

    // seconds ring (both screens)
    time_t now = time(nullptr);
    struct tm tmv;
    localtime_r(&now, &tmv);
    const int sec = tmv.tm_sec;
    for (int i = 0; i < clockface::kSecondsDotCount; ++i) {
        uint32_t c = (i < sec) ? clockface::kSecondsLit
                   : (i == sec) ? clockface::kSecondsHead
                   : clockface::kSecondsDim;
        if (_clockSecDots[i]) lv_obj_set_style_bg_color(_clockSecDots[i], hex(c), 0);
        if (_radarSecDots[i]) lv_obj_set_style_bg_color(_radarSecDots[i], hex(c), 0);
    }

    // --- placeholder clock face ---
    if (_clockDirty) {
        _clockDirty = false;
        int hh = tmv.tm_hour;
        if (!_clock24h) { hh = hh % 12; if (hh == 0) hh = 12; }
        char buf[16];
        snprintf(buf, sizeof(buf), "%02d:%02d", hh, tmv.tm_min);
        lv_label_set_text(_clockTimeLabel, buf);
        lv_label_set_text(_clockHeadLabel, _airport[0] ? _airport : "LOCAL TIME");
        static const char* wd[7] = {"SUN","MON","TUE","WED","THU","FRI","SAT"};
        snprintf(buf, sizeof(buf), "%s %d", wd[tmv.tm_wday % 7], tmv.tm_mday);
        lv_label_set_text(_clockFootLabel, buf);
    }
    // info row rotates every kInfoFieldSec
    int64_t nowMs = esp_timer_get_time() / 1000;
    if (nowMs - _infoFieldSinceMs > (int64_t)(clockface::kInfoFieldSec * 1000)) {
        _infoFieldSinceMs = nowMs;
        _infoFieldIdx++;
    }
    {
        char info[24];
        const char* unit = _useMiles ? "F" : "C";
        switch (_infoFieldIdx % 4) {
            case 0:
                if (_wxValid) snprintf(info, sizeof(info), "%d\xC2\xB0%s", (int)lroundf(_tempF), unit);
                else snprintf(info, sizeof(info), "%s %d", "DAY", tmv.tm_mday);
                break;
            case 1:
                if (_wxValid) snprintf(info, sizeof(info), "%d%% RH", _humidity);
                else snprintf(info, sizeof(info), "%u PLANES", (unsigned)_acCount);
                break;
            case 2: snprintf(info, sizeof(info), "%u PLANES", (unsigned)_acCount); break;
            default: {
                static const char* wd[7] = {"SUN","MON","TUE","WED","THU","FRI","SAT"};
                snprintf(info, sizeof(info), "%s %d", wd[tmv.tm_wday % 7], tmv.tm_mday);
            }
        }
        lv_label_set_text(_clockInfoLabel, info);
    }

    // --- placeholder radar face ---
    if (_radarDirty) {
        _radarDirty = false;
        char rbuf[32];
        char rlabel[12];
        radar::formatCurrentRing3Label(rlabel, sizeof(rlabel));
        snprintf(rbuf, sizeof(rbuf), "%s  %u ac", rlabel, (unsigned)_acCount);
        lv_label_set_text(_radarInfoLabel, rbuf);
    }
}
