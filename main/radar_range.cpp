#include "radar_range.h"
#include "radar_theme.h"

#include <cmath>
#include <cstdio>

namespace radar {
namespace {

constexpr float kKmPerMile = 1.609344f;

int  s_index     = 1;
bool s_use_miles = false;

}  // namespace

void rangeSetState(int index, bool use_miles) {
    s_index = (index >= 0 && index < (int)kRangePresetCount) ? index : 1;
    s_use_miles = use_miles;
}

void rangeNext() {
    s_index = (s_index + 1) % (int)kRangePresetCount;
}

int rangeIndex() { return s_index; }

const RangePreset& rangeCurrent() { return kRangePresets[s_index]; }

bool rangeUseMiles() { return s_use_miles; }

float fetchRadiusKm() {
    const float outer_km = rangeCurrent().outer_km;
    const float screen_r_px =
        (float)(kCenterX - kBeyondRingScreenMarginPx);
    return outer_km * (screen_r_px / (float)kGridOuterRadius);
}

void formatRing3Label(char* buf, size_t len, float ring3_km, bool use_miles) {
    if (use_miles) {
        int mi = (int)lroundf(ring3_km / kKmPerMile);
        snprintf(buf, len, "%dmi", mi);
    } else {
        int km = (int)lroundf(ring3_km);
        snprintf(buf, len, "%dkm", km);
    }
}

void formatCurrentRing3Label(char* buf, size_t len) {
    formatRing3Label(buf, len, rangeCurrent().ring3_km, s_use_miles);
}

}  // namespace radar
