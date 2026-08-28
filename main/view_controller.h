// view_controller.h — which face is on screen and when to swap.
//
// Ported from the desktop prototype's view_manager.py. LVGL owns the
// actual crossfade (lv_scr_load_anim); this just tracks the mode and the
// dwell timer and tells the app when to call showView().
//
//   MODE_NORMAL : alternate clock / radar on the dwell timers
//   MODE_CLOCK  : pinned to the clock face
//   MODE_RADAR  : pinned to the radar face

#pragma once

#include <cstdint>

enum class View  { CLOCK, RADAR };
enum class ViewMode { NORMAL, CLOCK, RADAR };

class ViewController {
public:
    explicit ViewController(ViewMode mode = ViewMode::NORMAL);

    // Advance the dwell timer. Returns true exactly on the tick where the
    // active view should change (the app then calls the driver's
    // showView()). `dtMs` is elapsed milliseconds since the last call.
    bool update(uint32_t dtMs);

    View     active() const { return _active; }
    ViewMode mode()   const { return _mode; }

    void setMode(ViewMode mode);
    // Jump to `v` now (e.g. a button press). Returns true if it changed.
    bool force(View v);

private:
    ViewMode _mode;
    View     _active;
    uint32_t _dwellMs = 0;
};
