// radar_range.h — range presets + fetch-radius + label formatting.
//
// Ported from .reference/ESP32-Plane-Radar/src/ui/radar_range.cpp. The
// Arduino version persisted the index/units in NVS itself; here they're
// owned by DeskradarClockPreferences and pushed in via setState().

#pragma once

#include <cstddef>
#include <cstdint>

namespace radar {

struct RangePreset {
    float ring3_km;   // distance shown on ring 3 (three quarters of outer)
    float outer_km;
};

constexpr float kRing3ToOuterKm = 4.0f / 3.0f;

constexpr RangePreset kRangePresets[] = {
    {5.0f,  5.0f  * kRing3ToOuterKm},
    {10.0f, 10.0f * kRing3ToOuterKm},
    {15.0f, 15.0f * kRing3ToOuterKm},
    {25.0f, 25.0f * kRing3ToOuterKm},
};
constexpr size_t kRangePresetCount =
    sizeof(kRangePresets) / sizeof(kRangePresets[0]);

// Called from the app after preferences load / on a portal save.
void rangeSetState(int index, bool use_miles);

// Cycle the preset (button/prototype-V equivalent). Does not persist —
// the caller updates preferences.
void rangeNext();

int                rangeIndex();
const RangePreset& rangeCurrent();
bool               rangeUseMiles();

// ADS-B fetch radius (km): scaled to the screen edge so beyond-ring dots
// still have data.
float fetchRadiusKm();

// e.g. "10km" / "6mi".
void formatRing3Label(char* buf, size_t len, float ring3_km, bool use_miles);
void formatCurrentRing3Label(char* buf, size_t len);

}  // namespace radar
