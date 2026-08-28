#include "radar_math.h"
#include "radar_range.h"
#include "radar_theme.h"

#include <cmath>

namespace radar {
namespace {

constexpr float kKmPerDeg = 111.0f;

double s_center_lat = 52.3676;
double s_center_lon = 4.9041;

int distSqFromCenter(int x, int y) {
    const int dx = x - kCenterX;
    const int dy = y - kCenterY;
    return dx * dx + dy * dy;
}

}  // namespace

void radarMathSetCenter(double lat, double lon) {
    s_center_lat = lat;
    s_center_lon = lon;
}

void offsetKmFromCenter(float lat, float lon,
                        float* dx_km, float* dy_km, float* dist_km) {
    *dx_km = (float)((double)lon - s_center_lon) * kKmPerDeg;
    *dy_km = (float)((double)lat - s_center_lat) * kKmPerDeg;
    *dist_km = sqrtf((*dx_km) * (*dx_km) + (*dy_km) * (*dy_km));
}

float innerRingMaxKm() {
    const float outer_km = rangeCurrent().outer_km;
    return outer_km * ((float)(kGridOuterRadius - kAircraftInsideRingInsetPx) /
                       (float)kGridOuterRadius);
}

bool isInsideOuterRingKm(float dist_km) {
    return dist_km <= innerRingMaxKm();
}

Point latLonToScreen(float lat, float lon) {
    const float outer_km   = rangeCurrent().outer_km;
    const float px_per_km  = (float)kGridOuterRadius / outer_km;
    float dx_km = 0, dy_km = 0, dist_km = 0;
    offsetKmFromCenter(lat, lon, &dx_km, &dy_km, &dist_km);
    return Point{
        kCenterX + (int)lroundf(dx_km * px_per_km),
        kCenterY - (int)lroundf(dy_km * px_per_km),
    };
}

bool beyondRingEdgeDot(float lat, float lon, Point* out) {
    float dx_km = 0, dy_km = 0, dist_km = 0;
    offsetKmFromCenter(lat, lon, &dx_km, &dy_km, &dist_km);
    if (dist_km < 0.01f || isInsideOuterRingKm(dist_km)) return false;

    const int rim_r = kCenterX - kBeyondRingScreenMarginPx;
    const float angle_rad = atan2f(dx_km, dy_km);
    out->x = kCenterX + (int)lroundf(sinf(angle_rad) * rim_r);
    out->y = kCenterY - (int)lroundf(cosf(angle_rad) * rim_r);
    return true;
}

int speedLineLengthPx(float gs_knots) {
    if (gs_knots <= 0.0f) return 0;
    const float km_per_knot_per_horizon =
        1.852f * kAircraftTrackHorizonSec / 3600.0f;
    const float px = gs_knots * km_per_knot_per_horizon *
                     kGridOuterRadius / kAircraftTrackRefOuterKm *
                     kAircraftTrackLengthScale;
    const int len = (int)(px + 0.5f);
    return len < kAircraftSpeedLineMinPx ? kAircraftSpeedLineMinPx : len;
}

Point noseTip(int cx, int cy, float heading_deg) {
    constexpr float kDegToRad = 0.01745329252f;
    const float rad = heading_deg * kDegToRad;
    return Point{
        cx + (int)lroundf(sinf(rad) * kAircraftNoseLenPx),
        cy - (int)lroundf(cosf(rad) * kAircraftNoseLenPx),
    };
}

Point clipPointToOuterRing(int x0, int y0, int x1, int y1) {
    const int max_r = kGridOuterRadius;
    const int max_r_sq = max_r * max_r;
    if (distSqFromCenter(x1, y1) <= max_r_sq) return Point{x1, y1};

    const int dx = x1 - x0;
    const int dy = y1 - y0;
    float t = 1.0f;
    for (int step = 0; step < 20; ++step) {
        const int px = x0 + (int)lroundf(dx * t);
        const int py = y0 + (int)lroundf(dy * t);
        if (distSqFromCenter(px, py) <= max_r_sq) return Point{px, py};
        t -= 0.05f;
        if (t <= 0.0f) return Point{x0, y0};
    }
    return Point{x0, y0};
}

}  // namespace radar
