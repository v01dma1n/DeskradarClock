#include "flip_board.h"

#include "clock_theme.h"
#include "flipdot_font.h"

#include "esp_timer.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>

using namespace clockface;

namespace {

constexpr int kTimeCells = 5;              // H H : M M
constexpr int kInfoCellCount = kInfoCells; // from clock_theme.h (== 9)

// Time canvas: 4 digit cells (5 cols) + 1 narrow colon cell (kColonGlyphCols),
// each cellW = cols*kDigitDotPitch, plus kDigitCellGap between them, plus a
// little slack. Height = 7 rows * pitch + slack.
//   4*(5*7.6) + (3*7.6) + 4*2  ~= 152 + 23 + 8 = 183 -> 188
//   7*7.6 ~= 54 -> 56
constexpr int kTimeW = 188, kTimeH = 56;
constexpr int kInfoW = 168, kInfoH = 26;

alignas(4) uint8_t s_timeBuf[LV_CANVAS_BUF_SIZE(kTimeW, kTimeH, 16, LV_DRAW_BUF_ALIGN)];
alignas(4) uint8_t s_infoBuf[LV_CANVAS_BUF_SIZE(kInfoW, kInfoH, 16, LV_DRAW_BUF_ALIGN)];

const char* const kWeekday[7] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};

lv_color_t col(uint32_t rgb) { return lv_color_hex(rgb); }

void fillDot(lv_obj_t* canvas, int cx, int cy, int r, lv_color_t c, int w, int h) {
    const int r2 = r * r;
    for (int dy = -r; dy <= r; ++dy) {
        for (int dx = -r; dx <= r; ++dx) {
            if (dx * dx + dy * dy > r2) continue;
            const int x = cx + dx, y = cy + dy;
            if (x >= 0 && x < w && y >= 0 && y < h)
                lv_canvas_set_px(canvas, x, y, c, LV_OPA_COVER);
        }
    }
}

// Centre `src` into a fixed `cells`-wide blank-padded field.
void centre(char* dst, const char* src, int cells) {
    int len = (int)strlen(src);
    if (len > cells) len = cells;
    memset(dst, ' ', cells);
    dst[cells] = '\0';
    memcpy(dst + (cells - len) / 2, src, len);
}

}  // namespace

float FlipBoard::Cell::progress(int rippleMs) const {
    if (!anim) return 1.0f;
    if (elapsedMs <= 0) return 0.0f;
    const float p = (float)elapsedMs / (float)rippleMs;
    return p > 1.0f ? 1.0f : p;
}

void FlipBoard::build(lv_obj_t* parent) {
    _parent = parent;
    lv_obj_set_style_bg_color(parent, col(kBoardBg), 0);
    lv_obj_set_style_pad_all(parent, 0, 0);
    lv_obj_set_scrollbar_mode(parent, LV_SCROLLBAR_MODE_OFF);

    _headLabel = lv_label_create(parent);
    lv_obj_set_style_text_font(_headLabel, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(_headLabel, col(kHeaderColor), 0);
    lv_label_set_text(_headLabel, "LOCAL TIME");
    lv_obj_align(_headLabel, LV_ALIGN_TOP_MID, 0, kHeaderY);

    _footLabel = lv_label_create(parent);
    lv_obj_set_style_text_font(_footLabel, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(_footLabel, col(kFooterColor), 0);
    lv_label_set_text(_footLabel, "");
    lv_obj_align(_footLabel, LV_ALIGN_BOTTOM_MID, 0, -(240 - kFooterY));

    _timeCanvas = lv_canvas_create(parent);
    lv_canvas_set_buffer(_timeCanvas, s_timeBuf, kTimeW, kTimeH, LV_COLOR_FORMAT_RGB565);
    lv_canvas_fill_bg(_timeCanvas, col(kBoardBg), LV_OPA_COVER);
    lv_obj_align(_timeCanvas, LV_ALIGN_CENTER, 0, kTimeRowCenterY - 120);

    _infoCanvas = lv_canvas_create(parent);
    lv_canvas_set_buffer(_infoCanvas, s_infoBuf, kInfoW, kInfoH, LV_COLOR_FORMAT_RGB565);
    lv_canvas_fill_bg(_infoCanvas, col(kBoardBg), LV_OPA_COVER);
    lv_obj_align(_infoCanvas, LV_ALIGN_CENTER, 0, kInfoRowCenterY - 120);

    _timeRow.count     = kTimeCells;
    _timeRow.rippleMs  = kFlipRippleMs;
    _timeRow.staggerMs = kFlipCellStaggerMs;

    _infoRow.count     = kInfoCellCount;
    _infoRow.rippleMs  = kInfoFlipRippleMs;
    _infoRow.staggerMs = kInfoFlipCellStaggerMs;

    _animTimer = lv_timer_create(animTimerCb, 33, this);
    _lastAnimMs = esp_timer_get_time() / 1000;
}

void FlipBoard::setRowText(Row& row, const char* text) {
    for (int i = 0; i < row.count; ++i) {
        const char ch = text[i] ? text[i] : ' ';
        if (ch == row.cells[i].target) continue;
        row.cells[i].target = ch;
        if (_firstDraw) {
            row.cells[i].shown = ch;
            row.cells[i].anim = false;
        } else {
            row.cells[i].elapsedMs = -i * row.staggerMs;
            row.cells[i].anim = true;
        }
    }
}

bool FlipBoard::tickRow(Row& row, uint32_t dtMs) {
    bool active = false;
    for (int i = 0; i < row.count; ++i) {
        Cell& c = row.cells[i];
        if (!c.anim) continue;
        c.elapsedMs += (int32_t)dtMs;
        if (c.elapsedMs >= row.rippleMs) {
            c.shown = c.target;
            c.anim = false;
        } else {
            active = true;
        }
    }
    return active;
}

void FlipBoard::renderRow(lv_obj_t* canvas, const Row& row, float pitch, float dotR) {
    const bool isTime = (canvas == _timeCanvas);
    const int w = isTime ? kTimeW : kInfoW;
    const int h = isTime ? kTimeH : kInfoH;
    const int gap = isTime ? kDigitCellGap : kInfoCellGap;
    lv_canvas_fill_bg(canvas, col(kBoardBg), LV_OPA_COVER);

    // The colon in HH:MM only lights two columns, so it gets a narrow cell —
    // otherwise the digits are pushed apart by a big empty gap in the middle.
    auto cols = [&](const Cell& c) -> int {
        return (isTime && c.target == ':') ? kColonGlyphCols : flipdot::COLS;
    };

    int total = (row.count - 1) * gap;
    for (int i = 0; i < row.count; ++i) total += (int)(cols(row.cells[i]) * pitch);
    int x0 = (w - total) / 2;
    const int y0 = (h - (int)(flipdot::ROWS * pitch)) / 2;

    const lv_color_t lit = col(kDotLit);
    const lv_color_t dim = col(kDotDim);
    const int litR = (int)lroundf(dotR);
    const int dimR = (int)lroundf(dotR * kDotDimRadiusScale);

    for (int i = 0; i < row.count; ++i) {
        const Cell& cell = row.cells[i];
        const int nc = cols(cell);
        const int cellW = (int)(nc * pitch);
        const float p = cell.progress(row.rippleMs);
        const int splitX = (int)(p * cellW);   // left of this = new glyph
        const uint8_t* gNew = flipdot::glyph(cell.target);
        const uint8_t* gOld = flipdot::glyph(cell.shown);

        for (int c = 0; c < nc; ++c) {
            const int localX = (int)((c + 0.5f) * pitch);
            const uint8_t* g = (localX < splitX) ? gNew : gOld;
            const int cx = x0 + localX;
            for (int r = 0; r < flipdot::ROWS; ++r) {
                const bool on = g[c] & (1 << r);
                const int cy = y0 + (int)((r + 0.5f) * pitch);
                if (on) fillDot(canvas, cx, cy, litR, lit, w, h);
                else    fillDot(canvas, cx, cy, dimR, dim, w, h);
            }
        }
        x0 += cellW + gap;
    }
    lv_obj_invalidate(canvas);
}

void FlipBoard::animTimerCb(lv_timer_t* t) {
    static_cast<FlipBoard*>(lv_timer_get_user_data(t))->onAnimTick();
}

void FlipBoard::onAnimTick() {
    // Keep the clock current every tick so the first animation after a
    // long idle sees a ~33 ms dt, not the whole idle span (which would
    // settle every cell instantly and skip the wipe).
    const int64_t now = esp_timer_get_time() / 1000;
    const uint32_t dt = (uint32_t)(now - _lastAnimMs);
    _lastAnimMs = now;

    if (!_timeAnimActive && !_infoAnimActive) return;

    if (_timeAnimActive) {
        _timeAnimActive = tickRow(_timeRow, dt);
        renderRow(_timeCanvas, _timeRow, kDigitDotPitch, kDigitDotRadius);
    }
    if (_infoAnimActive) {
        _infoAnimActive = tickRow(_infoRow, dt);
        renderRow(_infoCanvas, _infoRow, kInfoDotPitch, kInfoDotRadius);
    }
}

void FlipBoard::update(bool use24h, bool celsius, const char* airport,
                       float tempF, int humidity, bool wxValid, uint32_t planeCount) {
    const time_t now = time(nullptr);
    struct tm tmv;
    localtime_r(&now, &tmv);

    // --- time row ---
    int hh = tmv.tm_hour;
    if (!use24h) { hh %= 12; if (hh == 0) hh = 12; }
    char t[8];
    snprintf(t, sizeof(t), use24h ? "%02d:%02d" : "%2d:%02d", hh, tmv.tm_min);
    if (strcmp(t, _shownTime) != 0) {
        strcpy(_shownTime, t);
        setRowText(_timeRow, t);
        if (_firstDraw) renderRow(_timeCanvas, _timeRow, kDigitDotPitch, kDigitDotRadius);
        else _timeAnimActive = true;
    }

    // --- info row rotation ---
    const int64_t nowMs = esp_timer_get_time() / 1000;
    if (nowMs - _infoSinceMs > (int64_t)(kInfoFieldSec * 1000)) {
        _infoSinceMs = nowMs;
        _infoIdx++;
    }
    static const char* kAll[4] = {"TEMP", "HUMID", "DATE", "PLANES"};
    const char* enabled[4];
    int nEnabled = 0;
    for (int i = 0; i < 4; ++i) {
        if (!wxValid && (i == 0 || i == 1)) continue;
        enabled[nEnabled++] = kAll[i];
    }
    const char* field = enabled[_infoIdx % nEnabled];

    char val[16];
    if (strcmp(field, "TEMP") == 0) {
        // WeatherManager always fetches OWM units=imperial, so tempF really is
        // Fahrenheit; convert here when the board shows a 'C' label.
        const float t = celsius ? (tempF - 32.0f) * (5.0f / 9.0f) : tempF;
        snprintf(val, sizeof(val), "%d~%c", (int)lroundf(t), celsius ? 'C' : 'F');
    }
    else if (strcmp(field, "HUMID") == 0)
        snprintf(val, sizeof(val), "%d%% RH", humidity);
    else if (strcmp(field, "DATE") == 0)
        snprintf(val, sizeof(val), "%s %d", kWeekday[tmv.tm_wday % 7], tmv.tm_mday);
    else
        snprintf(val, sizeof(val), "%u PLANE%s", (unsigned)planeCount,
                 planeCount == 1 ? "" : "S");

    char info[kInfoCellCount + 1];
    centre(info, val, kInfoCellCount);
    if (strcmp(info, _shownInfo) != 0) {
        strcpy(_shownInfo, info);
        setRowText(_infoRow, info);
        if (_firstDraw) renderRow(_infoCanvas, _infoRow, kInfoDotPitch, kInfoDotRadius);
        else _infoAnimActive = true;
    }

    _firstDraw = false;

    // --- header / footer (plain labels, no wipe) ---
    const char* head = (airport && airport[0]) ? airport : "LOCAL TIME";
    if (strcmp(head, _shownHead) != 0) {
        strncpy(_shownHead, head, sizeof(_shownHead) - 1);
        lv_label_set_text(_headLabel, _shownHead);
    }
    char foot[16];
    snprintf(foot, sizeof(foot), "%s %d", kWeekday[tmv.tm_wday % 7], tmv.tm_mday);
    if (strcmp(foot, _shownFoot) != 0) {
        strcpy(_shownFoot, foot);
        lv_label_set_text(_footLabel, foot);
    }
}
