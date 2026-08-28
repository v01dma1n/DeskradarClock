// radar_face.h — the ADS-B radar view, on LVGL.
//
// Ported from .reference/ESP32-Plane-Radar/src/ui/radar_display.cpp +
// runway_overlay.cpp (and the desktop prototype's radar_display.py).
//
// Static grid (rings / crosshairs / centre dot / N-S-E-W / scale label)
// is built once as plain LVGL objects — it never animates, so the
// per-frame cost is zero. Aircraft are drawn from pools of lv_line
// objects (heading triangle = a closed 3-point line, speed vector = a
// 2-point line) plus lv_label tags, repositioned when new ADS-B data
// arrives (~every 3 s, so full-screen invalidation on rebuild is fine —
// this is not a 30 Hz animation). Runway lines rebuild only on a
// location / range change.
//
// All methods run in the LVGL timer context (the driver's onUiTick), so
// no extra lvgl_port lock is taken here.

#pragma once

#include "adsb_manager.h"
#include "lvgl.h"

#include <cstddef>

class RadarFace {
public:
    // Build the static grid + object pools as children of `parent`.
    void build(lv_obj_t* parent);

    // A range-preset or centre-location change: refresh the scale label
    // and rebuild the runway overlay on the next update().
    void markGeoDirty() { _geoDirty = true; }

    // Lay out `n` aircraft (called when fresh ADS-B data arrives).
    void update(const adsb::Aircraft* list, size_t n);

private:
    static constexpr int kSymbolSlots     = 20;
    static constexpr int kRimSlots        = 32;
    static constexpr int kRunwaySlots     = 20;
    static constexpr int kRunwayLabelSlots = 8;

    void buildGrid(lv_obj_t* parent);
    void rebuildRunways();
    void refreshScaleLabel();

    lv_obj_t* _parent = nullptr;
    lv_obj_t* _scaleLabel = nullptr;

    // aircraft symbol pool
    lv_obj_t* _tri[kSymbolSlots]  = {};
    lv_obj_t* _vec[kSymbolSlots]  = {};
    lv_obj_t* _tag[kSymbolSlots]  = {};
    lv_point_precise_t _triPts[kSymbolSlots][4] = {};
    lv_point_precise_t _vecPts[kSymbolSlots][2] = {};

    lv_obj_t* _rim[kRimSlots] = {};

    // runway overlay pool
    lv_obj_t* _rwy[kRunwaySlots] = {};
    lv_point_precise_t _rwyPts[kRunwaySlots][2] = {};
    lv_obj_t* _rwyLabel[kRunwayLabelSlots] = {};

    bool _geoDirty = true;
    bool _runwaysBuilt = false;
};
