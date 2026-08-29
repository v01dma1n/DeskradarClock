// flip_board.h — the departure-board clock view, on LVGL.
//
// Ported from the desktop prototype's flip_board.py. Two lv_canvas rows
// (HH:MM + a rotating info row) rendered as 5x7 dot-matrix cells, plus a
// plain-text amber header (airport / "LOCAL TIME") and footer (date).
//
// A cell whose target character changes animates a left-to-right wipe
// (new pattern behind the sweep, old ahead) over kFlipRippleMs, cells
// staggered by kFlipCellStaggerMs so HH:MM "runs". Driven by a private
// ~30 ms lv_timer that does nothing while every cell is settled.
//
// update() runs in the LVGL timer context (the driver's onUiTick); the
// animation timer runs in the same LVGL task context — no extra
// lvgl_port lock is taken here.

#pragma once

#include "lvgl.h"

#include <cstddef>
#include <cstdint>

class FlipBoard {
public:
    void build(lv_obj_t* parent);

    // Called every UI tick. `celsius` selects the info-row temperature
    // unit; `planeCount` feeds the "N PLANES" field. Reads wall time
    // internally.
    void update(bool use24h, bool celsius, const char* airport,
                float tempF, int humidity, bool wxValid, uint32_t planeCount);

private:
    static constexpr int kMaxCells = 9;

    struct Cell {
        char    shown = ' ';
        char    target = ' ';
        int32_t elapsedMs = 0;
        bool    anim = false;
        float   progress(int rippleMs) const;
    };
    struct Row {
        Cell cells[kMaxCells];
        int  count = 0;
        int  rippleMs = 180;    // per-cell flip duration; overridden per row in build()
        int  staggerMs = 25;    // delay added per cell so the flip front sweeps
    };

    void setRowText(Row& row, const char* text);
    bool tickRow(Row& row, uint32_t dtMs);          // returns true if still animating
    void renderRow(lv_obj_t* canvas, const Row& row, float pitch, float dotR);

    static void animTimerCb(lv_timer_t* t);
    void onAnimTick();

    lv_obj_t* _parent    = nullptr;
    lv_obj_t* _headLabel = nullptr;
    lv_obj_t* _footLabel = nullptr;
    lv_obj_t* _timeCanvas = nullptr;
    lv_obj_t* _infoCanvas = nullptr;
    lv_timer_t* _animTimer = nullptr;

    Row _timeRow;
    Row _infoRow;
    bool _timeAnimActive = false;
    bool _infoAnimActive = false;
    bool _firstDraw = true;
    int64_t _lastAnimMs = 0;

    char _shownTime[8]  = {};
    char _shownInfo[16] = {};
    char _shownHead[16] = {};
    char _shownFoot[16] = {};

    uint32_t _infoIdx = 0;
    int64_t  _infoSinceMs = 0;
};
