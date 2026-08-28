#include "radar_face.h"

#include "radar_theme.h"
#include "radar_range.h"
#include "radar_math.h"
#include "large_airports.h"

#include "esp_log.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

using namespace radar;
namespace apt = data::large_airports;

namespace {

const char* TAG = "radar_face";
constexpr float kDegToRad = 0.01745329252f;

lv_color_t col(uint32_t rgb) { return lv_color_hex(rgb); }

int distSq(int x, int y) {
    const int dx = x - kCenterX, dy = y - kCenterY;
    return dx * dx + dy * dy;
}

lv_obj_t* makeDot(lv_obj_t* parent, int d, uint32_t rgb) {
    lv_obj_t* o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, d, d);
    lv_obj_set_style_radius(o, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(o, col(rgb), 0);
    return o;
}

lv_obj_t* makeLine(lv_obj_t* parent, int width, uint32_t rgb) {
    lv_obj_t* o = lv_line_create(parent);
    lv_obj_set_pos(o, 0, 0);
    lv_obj_set_size(o, kSize, kSize);
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_set_style_line_width(o, width, 0);
    lv_obj_set_style_line_color(o, col(rgb), 0);
    lv_obj_set_style_line_rounded(o, true, 0);
    return o;
}

void setPos(lv_obj_t* dot, int cx, int cy) {
    lv_coord_t d = lv_obj_get_width(dot);
    lv_obj_set_pos(dot, cx - d / 2, cy - d / 2);
}

void hide(lv_obj_t* o) { if (o) lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN); }
void show(lv_obj_t* o) { if (o) lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN); }

bool segmentIntersectsDisc(int x0, int y0, int x1, int y1) {
    const int r_sq = kGridOuterRadius * kGridOuterRadius;
    if (distSq(x0, y0) <= r_sq || distSq(x1, y1) <= r_sq) return true;
    const int dx = x1 - x0, dy = y1 - y0;
    const int fx = x0 - kCenterX, fy = y0 - kCenterY;
    const int a = dx * dx + dy * dy;
    if (a == 0) return false;
    const int b = 2 * (fx * dx + fy * dy);
    const int c = fx * fx + fy * fy - r_sq;
    float disc = (float)b * b - 4.0f * a * c;
    if (disc < 0) return false;
    disc = sqrtf(disc);
    const float inv2a = 1.0f / (2.0f * a);
    const float t0 = (-b - disc) * inv2a;
    const float t1 = (-b + disc) * inv2a;
    return (t0 >= 0 && t0 <= 1) || (t1 >= 0 && t1 <= 1);
}

struct Rect { int x, y, w, h; };
bool overlap(const Rect& a, const Rect& b) {
    return a.x < b.x + b.w && b.x < a.x + a.w &&
           a.y < b.y + b.h && b.y < a.y + a.h;
}

}  // namespace

void RadarFace::build(lv_obj_t* parent) {
    _parent = parent;
    lv_obj_set_style_bg_color(parent, col(kColorBackground), 0);
    lv_obj_set_style_pad_all(parent, 0, 0);
    lv_obj_set_scrollbar_mode(parent, LV_SCROLLBAR_MODE_OFF);

    buildGrid(parent);

    for (int i = 0; i < kRunwaySlots; ++i) {
        _rwy[i] = makeLine(parent, 2, kColorRunway);
        hide(_rwy[i]);
    }
    for (int i = 0; i < kRunwayLabelSlots; ++i) {
        _rwyLabel[i] = lv_label_create(parent);
        lv_obj_set_style_text_font(_rwyLabel[i], &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(_rwyLabel[i], col(kColorRunwayLabel), 0);
        hide(_rwyLabel[i]);
    }
    for (int i = 0; i < kRimSlots; ++i) {
        _rim[i] = makeDot(parent, kBeyondRingDotRadiusPx * 2, kColorAircraft);
        hide(_rim[i]);
    }
    for (int i = 0; i < kSymbolSlots; ++i) {
        _tri[i] = makeLine(parent, 3, kColorAircraft);
        hide(_tri[i]);
        _vec[i] = makeLine(parent, 2, kColorTrackVector);
        hide(_vec[i]);
        _tag[i] = lv_label_create(parent);
        lv_obj_set_style_text_font(_tag[i], &lv_font_montserrat_12, 0);
        lv_label_set_recolor(_tag[i], true);   // per-line colour via #RRGGBB ...#
        lv_label_set_text(_tag[i], "");
        hide(_tag[i]);
    }
}

void RadarFace::buildGrid(lv_obj_t* parent) {
    for (int i = 1; i <= kRingCount; ++i) {
        const int rr = (kGridOuterRadius * i) / kRingCount;
        lv_obj_t* ring = lv_obj_create(parent);
        lv_obj_remove_style_all(ring);
        lv_obj_set_size(ring, rr * 2 + 1, rr * 2 + 1);
        lv_obj_set_style_radius(ring, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_border_width(ring, 1, 0);
        lv_obj_set_style_border_color(ring, col(kColorGrid), 0);
        lv_obj_set_style_bg_opa(ring, LV_OPA_TRANSP, 0);
        lv_obj_center(ring);
    }

    static lv_point_precise_t vpts[2], hpts[2];
    vpts[0] = {kCenterX, kCenterY - kGridOuterRadius};
    vpts[1] = {kCenterX, kCenterY + kGridOuterRadius};
    hpts[0] = {kCenterX - kGridOuterRadius, kCenterY};
    hpts[1] = {kCenterX + kGridOuterRadius, kCenterY};
    lv_obj_t* v = makeLine(parent, 1, kColorGrid);
    lv_line_set_points(v, vpts, 2);
    lv_obj_t* h = makeLine(parent, 1, kColorGrid);
    lv_line_set_points(h, hpts, 2);

    lv_obj_t* center = makeDot(parent, kCenterDotRadius * 2, kColorLabel);
    setPos(center, kCenterX, kCenterY);

    const char* cardName[4] = {"N", "S", "E", "W"};
    const lv_align_t cardAlign[4] = {LV_ALIGN_TOP_MID, LV_ALIGN_BOTTOM_MID,
                                     LV_ALIGN_RIGHT_MID, LV_ALIGN_LEFT_MID};
    for (int i = 0; i < 4; ++i) {
        lv_obj_t* l = lv_label_create(parent);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(l, col(kColorLabel), 0);
        lv_label_set_text(l, cardName[i]);
        lv_obj_align(l, cardAlign[i], 0, 0);
    }

    _scaleLabel = lv_label_create(parent);
    lv_obj_set_style_text_font(_scaleLabel, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(_scaleLabel, col(kColorGrid), 0);
    lv_obj_set_style_bg_color(_scaleLabel, col(kColorBackground), 0);
    lv_obj_set_style_bg_opa(_scaleLabel, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_hor(_scaleLabel, 2, 0);
    lv_obj_align(_scaleLabel, LV_ALIGN_RIGHT_MID,
                -(kSize - (kCenterX + kGridOuterRadius - kScaleGapFromOuterRing)), 0);
    refreshScaleLabel();
}

void RadarFace::refreshScaleLabel() {
    char buf[12];
    formatCurrentRing3Label(buf, sizeof(buf));
    lv_label_set_text(_scaleLabel, buf);
}

void RadarFace::rebuildRunways() {
    const float radiusKm = fetchRadiusKm();
    int lineN = 0, labelN = 0;
    uint16_t labelledAirport[kRunwayLabelSlots];   // airport indices that got a label

    for (size_t i = 0; i < apt::kRunwayCount && lineN < kRunwaySlots; ++i) {
        const apt::Runway& rw = apt::kRunways[i];
        const apt::Airport& ap = apt::kAirports[rw.airport_idx];

        float dx = 0, dy = 0, dist = 0;
        offsetKmFromCenter(ap.lat_e7 * 1e-7f, ap.lon_e7 * 1e-7f, &dx, &dy, &dist);
        if (dist > radiusKm) continue;

        Point le = latLonToScreen(rw.le_lat_e7 * 1e-7f, rw.le_lon_e7 * 1e-7f);
        Point he = latLonToScreen(rw.he_lat_e7 * 1e-7f, rw.he_lon_e7 * 1e-7f);
        if (!segmentIntersectsDisc(le.x, le.y, he.x, he.y)) continue;

        Point a = clipPointToOuterRing(he.x, he.y, le.x, le.y);
        Point b = clipPointToOuterRing(a.x, a.y, he.x, he.y);
        _rwyPts[lineN][0] = {a.x, a.y};
        _rwyPts[lineN][1] = {b.x, b.y};
        lv_line_set_points(_rwy[lineN], _rwyPts[lineN], 2);
        show(_rwy[lineN]);
        ++lineN;

        bool haveLabel = false;
        for (int j = 0; j < labelN; ++j)
            if (labelledAirport[j] == rw.airport_idx) { haveLabel = true; break; }
        if (!haveLabel && labelN < kRunwayLabelSlots) {
            labelledAirport[labelN] = rw.airport_idx;
            Point c = latLonToScreen(ap.lat_e7 * 1e-7f, ap.lon_e7 * 1e-7f);
            const int dxc = c.x - kCenterX, dyc = c.y - kCenterY;
            const float len = sqrtf((float)(dxc * dxc + dyc * dyc));
            if (len > kGridOuterRadius) {
                const float s = kGridOuterRadius / len;
                c.x = kCenterX + (int)lroundf(dxc * s);
                c.y = kCenterY + (int)lroundf(dyc * s);
            }
            lv_label_set_text(_rwyLabel[labelN], ap.ident);
            lv_obj_set_pos(_rwyLabel[labelN], c.x - 12, c.y - 6);
            show(_rwyLabel[labelN]);
            ++labelN;
        }
    }
    for (int i = lineN; i < kRunwaySlots; ++i) hide(_rwy[i]);
    for (int i = labelN; i < kRunwayLabelSlots; ++i) hide(_rwyLabel[i]);
    ESP_LOGD(TAG, "runways: %d lines, %d labels (radius %d km)", lineN, labelN,
             (int)lroundf(radiusKm));
}

void RadarFace::update(const adsb::Aircraft* list, size_t n) {
    if (_geoDirty) {
        _geoDirty = false;
        refreshScaleLabel();
        rebuildRunways();
    }

    // File-scope statics: update() only ever runs on the single LVGL timer
    // task, and these keep ~2 KB of transient arrays off that task's stack.
    struct Inside { const adsb::Aircraft* ac; int x, y, dsq; };
    struct RimD   { int x, y, dsq; };
    static Inside inside[adsb::kMaxAircraft];
    static RimD   rim[adsb::kMaxAircraft];
    size_t insideN = 0, rimN = 0;

    for (size_t i = 0; i < n && i < adsb::kMaxAircraft; ++i) {
        float dx = 0, dy = 0, dist = 0;
        offsetKmFromCenter(list[i].lat, list[i].lon, &dx, &dy, &dist);
        if (isInsideOuterRingKm(dist)) {
            Point p = latLonToScreen(list[i].lat, list[i].lon);
            inside[insideN++] = {&list[i], p.x, p.y, distSq(p.x, p.y)};
        } else {
            Point d;
            if (beyondRingEdgeDot(list[i].lat, list[i].lon, &d))
                rim[rimN++] = {d.x, d.y, distSq(d.x, d.y)};
        }
    }

    // painter's algorithm: far first
    std::sort(inside, inside + insideN,
              [](const Inside& a, const Inside& b) { return a.dsq > b.dsq; });
    std::sort(rim, rim + rimN,
              [](const RimD& a, const RimD& b) { return a.dsq > b.dsq; });

    for (int i = 0; i < kRimSlots; ++i) {
        if ((size_t)i < rimN) { setPos(_rim[i], rim[i].x, rim[i].y); show(_rim[i]); }
        else hide(_rim[i]);
    }

    Rect placed[kSymbolSlots];
    int placedN = 0;
    const size_t drawN = std::min(insideN, (size_t)kSymbolSlots);

    for (size_t s = 0; s < drawN; ++s) {
        const adsb::Aircraft& ac = *inside[s].ac;
        const int x = inside[s].x, y = inside[s].y;

        // heading triangle (closed 3-point line)
        const float rad = ac.noseDeg * kDegToRad;
        const float sh = sinf(rad), ch = cosf(rad);
        Point tip = noseTip(x, y, ac.noseDeg);
        const int bx = x - (int)lroundf(sh * kAircraftTailLenPx);
        const int by = y + (int)lroundf(ch * kAircraftTailLenPx);
        const int wx = (int)lroundf(ch * kAircraftTailHalfPx);
        const int wy = (int)lroundf(sh * kAircraftTailHalfPx);
        _triPts[s][0] = {tip.x, tip.y};
        _triPts[s][1] = {bx + wx, by + wy};
        _triPts[s][2] = {bx - wx, by - wy};
        _triPts[s][3] = {tip.x, tip.y};
        lv_line_set_points(_tri[s], _triPts[s], 4);
        show(_tri[s]);

        // speed vector
        const int len = speedLineLengthPx(ac.gsKnots);
        if (len > 0) {
            const float trad = ac.trackDeg * kDegToRad;
            int ex = tip.x + (int)lroundf(sinf(trad) * len);
            int ey = tip.y - (int)lroundf(cosf(trad) * len);
            Point e = clipPointToOuterRing(tip.x, tip.y, ex, ey);
            if (e.x != tip.x || e.y != tip.y) {
                _vecPts[s][0] = {tip.x, tip.y};
                _vecPts[s][1] = {e.x, e.y};
                lv_line_set_points(_vec[s], _vecPts[s], 2);
                show(_vec[s]);
            } else hide(_vec[s]);
        } else hide(_vec[s]);

        // tag: callsign (white) / type (amber) / altitude (cyan), one
        // recolour-markup label — "#RRGGBB text#" per line.
        char txt[80];
        int off = 0;
        if (ac.callsign[0])
            off += snprintf(txt + off, sizeof(txt) - off, "#%06X %s#",
                            (unsigned)(kColorLabel & 0xFFFFFF), ac.callsign);
        if (ac.type[0])
            off += snprintf(txt + off, sizeof(txt) - off, "%s#%06X %s#",
                            off ? "\n" : "", (unsigned)(kColorTagType & 0xFFFFFF), ac.type);
        if (ac.alt[0])
            off += snprintf(txt + off, sizeof(txt) - off, "%s#%06X %s#",
                            off ? "\n" : "", (unsigned)(kColorTagAltitude & 0xFFFFFF), ac.alt);

        int maxlen = (int)strlen(ac.callsign);
        maxlen = std::max(maxlen, (int)strlen(ac.type));
        maxlen = std::max(maxlen, (int)strlen(ac.alt));
        const int blockW = maxlen * 7 + 2;
        const int blockH = 3 * 14;
        const int symbolHalf = kAircraftNoseLenPx + kAircraftTailHalfPx;
        const bool onRight = x < kCenterX;
        int left = onRight ? std::min(x + symbolHalf + kAircraftLabelGapPx,
                                      kSize - blockW - 1)
                           : std::max(x - symbolHalf - kAircraftLabelGapPx - blockW, 1);
        int top = std::max(1, std::min(y - blockH / 2, kSize - blockH - 1));
        Rect r{left, top, blockW, blockH};

        bool clash = false;
        for (int p = 0; p < placedN; ++p)
            if (overlap(r, placed[p])) { clash = true; break; }
        if (clash || off == 0) {
            hide(_tag[s]);
        } else {
            placed[placedN++] = r;
            lv_label_set_text(_tag[s], txt);
            lv_obj_set_style_text_align(_tag[s],
                onRight ? LV_TEXT_ALIGN_LEFT : LV_TEXT_ALIGN_RIGHT, 0);
            lv_obj_set_width(_tag[s], blockW);
            lv_obj_set_pos(_tag[s], left, top);
            show(_tag[s]);
        }
    }
    for (int s = drawN; s < kSymbolSlots; ++s) {
        hide(_tri[s]); hide(_vec[s]); hide(_tag[s]);
    }
}
