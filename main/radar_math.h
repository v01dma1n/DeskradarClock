// radar_math.h — pure projection / geometry for the radar view.
//
// Ported from .reference/ESP32-Plane-Radar/src/ui/radar_display.cpp
// (the non-drawing parts). No LVGL. The centre lat/lon is module state,
// set by the app; the active range preset comes from radar_range.h.

#pragma once

namespace radar {

struct Point { int x; int y; };

void radarMathSetCenter(double lat, double lon);

// Flat-earth offset from the centre, in km. Also returns the distance.
void offsetKmFromCenter(float lat, float lon,
                        float* dx_km, float* dy_km, float* dist_km);

// Largest distance (km) whose symbol centroid still fits inside the ring.
float innerRingMaxKm();
bool  isInsideOuterRingKm(float dist_km);

// Project to the 240x240 screen (north = up).
Point latLonToScreen(float lat, float lon);

// Rim dot at the true bearing for a target outside the ring. Returns
// false for a target that is inside the ring or essentially at centre.
bool beyondRingEdgeDot(float lat, float lon, Point* out);

// Speed-vector length in px for a ground speed in knots (fixed screen
// scale, independent of the range zoom). 0 for gs <= 0.
int speedLineLengthPx(float gs_knots);

// Nose tip of the heading triangle centred at (cx,cy).
Point noseTip(int cx, int cy, float heading_deg);

// Clip (x1,y1) back along the segment from (x0,y0) so it lands on/inside
// the outer grid ring.
Point clipPointToOuterRing(int x0, int y0, int x1, int y1);

}  // namespace radar
