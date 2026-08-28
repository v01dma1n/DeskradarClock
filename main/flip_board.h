// flip_board.h — the departure-board clock view, on LVGL.
//
// Ported from the desktop prototype's flip_board.py. Two lv_canvas rows
// (HH:MM + a rotating info row) rendered as 5x7 dot-matrix cells, plus a
// plain-text amber header (airport / "LOCAL TIME") and footer (date).
//
// The left-to-right flip wipe on a digit change is NOT implemented yet —
// the canvas is redrawn instantly (the clock only changes once a minute).
// The seconds ring is drawn by the driver, shared with the radar view.
//
// update() runs in the LVGL timer context (the driver's onUiTick), so no
// extra lvgl_port lock is taken.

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
    void drawRow(lv_obj_t* canvas, const char* text, float pitch, float dotR);

    lv_obj_t* _parent    = nullptr;
    lv_obj_t* _headLabel = nullptr;
    lv_obj_t* _footLabel = nullptr;
    lv_obj_t* _timeCanvas = nullptr;
    lv_obj_t* _infoCanvas = nullptr;

    char _shownTime[8]  = {};
    char _shownInfo[16] = {};
    char _shownHead[16] = {};
    char _shownFoot[16] = {};

    uint32_t _infoIdx = 0;
    int64_t  _infoSinceMs = 0;
    int      _lastMin = -1;
};
