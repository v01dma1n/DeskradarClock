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

constexpr int kTimeW = 150, kTimeH = 40;
constexpr int kInfoW = 172, kInfoH = 28;

alignas(4) uint8_t s_timeBuf[LV_CANVAS_BUF_SIZE(kTimeW, kTimeH, 16, LV_DRAW_BUF_ALIGN)];
alignas(4) uint8_t s_infoBuf[LV_CANVAS_BUF_SIZE(kInfoW, kInfoH, 16, LV_DRAW_BUF_ALIGN)];

const char* const kWeekday[7] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};

lv_color_t col(uint32_t rgb) { return lv_color_hex(rgb); }

void fillDot(lv_obj_t* canvas, int cx, int cy, int r, lv_color_t c, lv_coord_t w, lv_coord_t h) {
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

// Centre `src` into a fixed `cells`-wide field (blank-padded both sides).
void centre(char* dst, size_t dstsz, const char* src, int cells) {
    int len = (int)strlen(src);
    if (len > cells) len = cells;
    memset(dst, ' ', cells);
    dst[cells] = '\0';
    const int start = (cells - len) / 2;
    memcpy(dst + start, src, len);
    (void)dstsz;
}

}  // namespace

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
}

void FlipBoard::drawRow(lv_obj_t* canvas, const char* text, float pitch, float dotR) {
    const bool isTime = (canvas == _timeCanvas);
    const int w = isTime ? kTimeW : kInfoW;
    const int h = isTime ? kTimeH : kInfoH;
    lv_canvas_fill_bg(canvas, col(kBoardBg), LV_OPA_COVER);

    const int cellW = (int)(flipdot::COLS * pitch);
    const int gap = isTime ? kDigitCellGap : kInfoCellGap;
    const int nCells = isTime ? kTimeCells : kInfoCellCount;
    const int total = nCells * cellW + (nCells - 1) * gap;
    int x0 = (w - total) / 2;
    const int y0 = (h - (int)(flipdot::ROWS * pitch)) / 2;

    const lv_color_t lit = col(kDotLit);
    const lv_color_t dim = col(kDotDim);
    const int litR = (int)lroundf(dotR);
    const int dimR = (int)lroundf(dotR * 0.5f);

    for (int i = 0; i < nCells && text[i]; ++i) {
        const uint8_t* g = flipdot::glyph(text[i]);
        for (int c = 0; c < flipdot::COLS; ++c) {
            for (int r = 0; r < flipdot::ROWS; ++r) {
                const bool on = g[c] & (1 << r);
                const int cx = x0 + (int)((c + 0.5f) * pitch);
                const int cy = y0 + (int)((r + 0.5f) * pitch);
                if (on) fillDot(canvas, cx, cy, litR, lit, w, h);
                else    fillDot(canvas, cx, cy, dimR, dim, w, h);
            }
        }
        x0 += cellW + gap;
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
        drawRow(_timeCanvas, t, kDigitDotPitch, kDigitDotRadius);
    }

    // --- info row rotation ---
    const int64_t nowMs = esp_timer_get_time() / 1000;
    if (nowMs - _infoSinceMs > (int64_t)(kInfoFieldSec * 1000)) {
        _infoSinceMs = nowMs;
        _infoIdx++;
    }
    // enabled fields: TEMP, HUMID (only if wx), DATE, PLANES
    static const char* kAll[4] = {"TEMP", "HUMID", "DATE", "PLANES"};
    const char* enabled[4];
    int nEnabled = 0;
    for (int i = 0; i < 4; ++i) {
        if (!wxValid && (i == 0 || i == 1)) continue;
        enabled[nEnabled++] = kAll[i];
    }
    const char* field = enabled[_infoIdx % nEnabled];

    char val[16];
    if (strcmp(field, "TEMP") == 0)
        snprintf(val, sizeof(val), "%d~%c", (int)lroundf(tempF), celsius ? 'C' : 'F');
    else if (strcmp(field, "HUMID") == 0)
        snprintf(val, sizeof(val), "%d%% RH", humidity);
    else if (strcmp(field, "DATE") == 0)
        snprintf(val, sizeof(val), "%s %d", kWeekday[tmv.tm_wday % 7], tmv.tm_mday);
    else
        snprintf(val, sizeof(val), "%u PLANE%s", (unsigned)planeCount,
                 planeCount == 1 ? "" : "S");

    char info[kInfoCellCount + 1];
    centre(info, sizeof(info), val, kInfoCellCount);
    if (strcmp(info, _shownInfo) != 0) {
        strcpy(_shownInfo, info);
        drawRow(_infoCanvas, info, kInfoDotPitch, kInfoDotRadius);
    }

    // --- header / footer ---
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
