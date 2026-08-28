#include "view_controller.h"
#include "clock_theme.h"

ViewController::ViewController(ViewMode mode)
    : _mode(mode),
      _active(mode == ViewMode::RADAR ? View::RADAR : View::CLOCK) {}

void ViewController::setMode(ViewMode mode) {
    _mode = mode;
    _dwellMs = 0;
    if (mode == ViewMode::CLOCK) force(View::CLOCK);
    else if (mode == ViewMode::RADAR) force(View::RADAR);
}

bool ViewController::force(View v) {
    if (v == _active) return false;
    _active = v;
    _dwellMs = 0;
    return true;
}

bool ViewController::update(uint32_t dtMs) {
    if (_mode != ViewMode::NORMAL) return false;

    _dwellMs += dtMs;
    const uint32_t limit = (_active == View::CLOCK)
        ? (uint32_t)(clockface::kClockDwellSec * 1000.0f)
        : (uint32_t)(clockface::kRadarDwellSec * 1000.0f);

    if (_dwellMs >= limit) {
        _active = (_active == View::CLOCK) ? View::RADAR : View::CLOCK;
        _dwellMs = 0;
        return true;
    }
    return false;
}
