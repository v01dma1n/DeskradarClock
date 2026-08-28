// radar_theme.h — radar view geometry + palette.
//
// Ported from the desktop prototype's radar_theme.py, which in turn
// ported the reference firmware's include/ui/radar_theme.h. Colours are
// RGB888 (0xRRGGBB) — the driver converts with lv_color_hex(). They are
// the *panel appearance* values (the GC9A01 is driven inverted + BGR, so
// the firmware's dark logical grid reads as vivid green on glass).

#pragma once

#include <cstdint>

namespace radar {

constexpr int kSize    = 240;
constexpr int kCenterX = kSize / 2;
constexpr int kCenterY = kSize / 2;

constexpr int kGridOuterRadius = 107;
constexpr int kRingCount       = 4;

constexpr int kCardinalNorthOffsetY = -1;
constexpr int kCardinalSouthOffsetY = 3;
constexpr int kScaleGapFromOuterRing = 6;

constexpr int kCenterDotRadius = 2;

// Filled aircraft symbol (nose triangle).
constexpr int kAircraftNoseLenPx  = 8;
constexpr int kAircraftTailLenPx  = 3;
constexpr int kAircraftTailHalfPx = 4;

// Track / speed vector — fixed screen scale, not tied to the range zoom.
constexpr float kAircraftTrackHorizonSec   = 60.0f;
constexpr int   kAircraftSpeedLineMinPx    = 2;
constexpr float kAircraftTrackRefOuterKm   = 13.3f;
constexpr float kAircraftTrackLengthScale  = 1.5f / 5.0f;

// Runway overlay.
constexpr float kRunwayLineHalfWidth = 1.0f;
constexpr int   kRunwayLabelGapPx    = 3;

constexpr int kAircraftLabelGapPx = 1;
constexpr int kAircraftInsideRingInsetPx =
    kAircraftNoseLenPx + kAircraftTailHalfPx + 1;

// Beyond-ring traffic: bearing cues on the screen rim.
constexpr int kBeyondRingDotRadiusPx   = 4;
constexpr int kBeyondRingScreenMarginPx = 2;

// --- palette (RGB888) ---
constexpr uint32_t kColorBackground  = 0x050C1E;
constexpr uint32_t kColorGrid        = 0x18AA30;
constexpr uint32_t kColorLabel       = 0xFFFFFF;
constexpr uint32_t kColorAircraft    = 0xFF0000;
constexpr uint32_t kColorTrackVector = 0xFF00FF;
constexpr uint32_t kColorTagType     = 0xFFC800;
constexpr uint32_t kColorTagAltitude = 0x5AC8FF;
constexpr uint32_t kColorRunway      = 0x3896AA;
constexpr uint32_t kColorRunwayLabel = 0x6ED2E6;
constexpr uint32_t kColorOfflineCue  = 0x96783C;

}  // namespace radar
