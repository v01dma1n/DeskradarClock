// clock_theme.h — flip-dot departure-board clock view: palette, geometry,
// timing. Ported from the desktop prototype's clock_theme.py.

#pragma once

#include <cstdint>

namespace clockface {

// --- palette (RGB888) ---
constexpr uint32_t kBoardBg      = 0x060608;
constexpr uint32_t kDotLit       = 0xFFB000;   // amber, a lit flip-dot
constexpr uint32_t kDotDim       = 0x0F0C06;   // an unlit flip-dot
constexpr uint32_t kHeaderColor  = 0xAA780A;
constexpr uint32_t kFooterColor  = 0xAA780A;
constexpr uint32_t kSecondsDim   = 0x1E1503;
constexpr uint32_t kSecondsLit   = 0xFFB000;
constexpr uint32_t kSecondsHead  = 0xFFECB4;

// --- dot-matrix glyph grid ---
constexpr int kGlyphCols = 5;
constexpr int kGlyphRows = 7;

// Time row (HH:MM) and info row cell geometry, in the 240px logical space.
constexpr float kDigitDotPitch  = 5.4f;
constexpr float kDigitDotRadius = 2.5f;
constexpr int   kDigitCellGap   = 3;
constexpr int   kTimeRowCenterY = 94;

constexpr float kInfoDotPitch   = 3.6f;
constexpr float kInfoDotRadius  = 1.7f;
constexpr int   kInfoCellGap    = 1;
constexpr int   kInfoRowCenterY = 150;
constexpr int   kInfoCells      = 9;

constexpr int kHeaderY = 20;
constexpr int kFooterY = 220;

// --- seconds ring (shared with the radar view) ---
constexpr int   kSecondsRingRadius = 116;
constexpr int   kSecondsDotCount   = 60;
constexpr float kSecondsDotRadius  = 1.4f;

// --- timing ---
constexpr float kClockDwellSec     = 5.0f;
constexpr float kRadarDwellSec     = 5.0f;
constexpr int   kViewTransitionMs  = 250;
constexpr float kInfoFieldSec      = 4.0f;
constexpr int   kFlipRippleMs      = 180;
constexpr int   kFlipCellStaggerMs = 25;

}  // namespace clockface
