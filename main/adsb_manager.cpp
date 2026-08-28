#include "adsb_manager.h"

#include "esp_http_client.h"
#include "esp_crt_bundle.h"
#include "esp_timer.h"
#include "esp_log.h"

#include "freertos/task.h"

#include "cJSON.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

namespace adsb {
namespace {

const char* TAG = "adsb";
constexpr float kKmPerNm = 1.852f;
constexpr uint32_t kRequestTimeoutMs = 10000;

// --- streaming JSON element extractor -------------------------------------
//
// The adsb.fi /v3 response over a busy metro area (20 NM, dozens of aircraft)
// is tens of KB. Buffering it in a std::string blew the heap: the string doubles
// its capacity and operator new can't find a contiguous block, which with C++
// exceptions disabled turns straight into abort(). So instead of accumulating
// the body we scan it byte-by-byte as it streams in and cJSON_Parse each
// element of the "ac" array on its own, keeping peak memory to ~one aircraft
// object. The response shape is {"ac":[{...},{...},...],"total":...} — "ac" is
// the first key, so "seen the first '['" is a good-enough "inside the array".

constexpr size_t kElementMax = 3072;   // one aircraft object is ~600-1000 B

struct StreamCtx {
    // scan state
    bool   sawArray  = false;   // passed the opening '[' of "ac"
    bool   capturing = false;   // mid-element (between its '{' and matching '}')
    bool   overflow  = false;   // current element exceeded kElementMax -> skip it
    bool   full      = false;   // hit `cap`, ignore the rest of the stream
    bool   inStr     = false;
    bool   esc       = false;
    int    brace     = 0;
    size_t curLen    = 0;
    char   cur[kElementMax];

    // outputs
    Aircraft* out       = nullptr;
    size_t    cap       = 0;
    size_t    count     = 0;
    bool      showGround = false;
};

// First present numeric member out of `keys`.
float firstNum(const cJSON* obj, std::initializer_list<const char*> keys) {
    for (const char* k : keys) {
        const cJSON* v = cJSON_GetObjectItemCaseSensitive(obj, k);
        if (cJSON_IsNumber(v)) return (float)v->valuedouble;
    }
    return 0.0f;
}

void trimCopy(char* dst, size_t dst_len, const char* src) {
    dst[0] = '\0';
    if (!src || dst_len == 0) return;
    size_t n = strnlen(src, dst_len - 1);
    while (n > 0 && src[n - 1] == ' ') --n;
    memcpy(dst, src, n);
    dst[n] = '\0';
}

bool isGround(const cJSON* plane) {
    const cJSON* ab = cJSON_GetObjectItemCaseSensitive(plane, "alt_baro");
    return cJSON_IsString(ab) && strcmp(ab->valuestring, "ground") == 0;
}

void formatAltitude(const cJSON* plane, char* out, size_t out_len) {
    out[0] = '\0';
    const cJSON* ab = cJSON_GetObjectItemCaseSensitive(plane, "alt_baro");
    if (cJSON_IsString(ab) && strcmp(ab->valuestring, "ground") == 0) {
        strncpy(out, "GND", out_len - 1);
        out[out_len - 1] = '\0';
        return;
    }
    float alt = 0;
    if (cJSON_IsNumber(ab)) alt = (float)ab->valuedouble;
    else {
        const cJSON* ag = cJSON_GetObjectItemCaseSensitive(plane, "alt_geom");
        if (cJSON_IsNumber(ag)) alt = (float)ag->valuedouble;
        else return;
    }
    snprintf(out, out_len, "%d ft", (int)lroundf(alt));
}

// Parse one complete {...} aircraft object and append it to ctx.out.
void processElement(StreamCtx& ctx, const char* json) {
    cJSON* plane = cJSON_Parse(json);
    if (!plane) return;

    const cJSON* jlat = cJSON_GetObjectItemCaseSensitive(plane, "lat");
    const cJSON* jlon = cJSON_GetObjectItemCaseSensitive(plane, "lon");
    if (!cJSON_IsNumber(jlat) || !cJSON_IsNumber(jlon)) { cJSON_Delete(plane); return; }
    if (isGround(plane) && !ctx.showGround)             { cJSON_Delete(plane); return; }

    Aircraft& a = ctx.out[ctx.count];
    a = Aircraft{};
    a.lat = (float)jlat->valuedouble;
    a.lon = (float)jlon->valuedouble;
    a.noseDeg  = firstNum(plane, {"true_heading", "mag_heading", "track", "dir"});
    a.trackDeg = firstNum(plane, {"track", "true_heading", "mag_heading", "dir"});
    a.gsKnots  = firstNum(plane, {"gs", "tas", "ias"});

    const cJSON* flight = cJSON_GetObjectItemCaseSensitive(plane, "flight");
    if (cJSON_IsString(flight) && flight->valuestring[0])
        trimCopy(a.callsign, sizeof(a.callsign), flight->valuestring);
    if (!a.callsign[0]) {
        const cJSON* hex = cJSON_GetObjectItemCaseSensitive(plane, "hex");
        if (cJSON_IsString(hex))
            trimCopy(a.callsign, sizeof(a.callsign), hex->valuestring);
    }
    const cJSON* t = cJSON_GetObjectItemCaseSensitive(plane, "t");
    if (cJSON_IsString(t)) trimCopy(a.type, sizeof(a.type), t->valuestring);
    formatAltitude(plane, a.alt, sizeof(a.alt));

    cJSON_Delete(plane);
    ++ctx.count;
    if (ctx.count >= ctx.cap) ctx.full = true;
}

void streamByte(StreamCtx& ctx, char c) {
    if (ctx.full) return;

    if (!ctx.sawArray) {
        if (c == '[') ctx.sawArray = true;
        return;
    }

    if (!ctx.capturing) {
        if (c == '{') {
            ctx.capturing = true;
            ctx.overflow  = false;
            ctx.inStr = false;
            ctx.esc   = false;
            ctx.brace = 1;
            ctx.curLen = 0;
            ctx.cur[ctx.curLen++] = c;
        }
        return;   // commas / whitespace / closing ']' between elements
    }

    // mid-element
    if (ctx.curLen < kElementMax - 1) ctx.cur[ctx.curLen++] = c;
    else ctx.overflow = true;

    if (ctx.inStr) {
        if (ctx.esc)            ctx.esc = false;
        else if (c == '\\')     ctx.esc = true;
        else if (c == '"')      ctx.inStr = false;
        return;
    }
    if (c == '"') { ctx.inStr = true; return; }
    if (c == '{') { ++ctx.brace; return; }
    if (c == '}') {
        if (--ctx.brace == 0) {
            ctx.capturing = false;
            if (!ctx.overflow) {
                ctx.cur[ctx.curLen] = '\0';
                processElement(ctx, ctx.cur);
            }
        }
    }
}

esp_err_t httpEventCb(esp_http_client_event_t* evt) {
    if (evt->event_id == HTTP_EVENT_ON_DATA && evt->user_data) {
        auto* ctx = static_cast<StreamCtx*>(evt->user_data);
        const char* d = static_cast<const char*>(evt->data);
        for (int i = 0; i < evt->data_len; ++i) streamByte(*ctx, d[i]);
    }
    return ESP_OK;
}

}  // namespace

AdsbManager::AdsbManager(std::function<bool()> okToFetch,
                         std::function<double()> centerLat,
                         std::function<double()> centerLon,
                         std::function<float()> fetchRadiusKm,
                         std::function<bool()> showGround)
    : _ok(std::move(okToFetch)),
      _lat(std::move(centerLat)),
      _lon(std::move(centerLon)),
      _radiusKm(std::move(fetchRadiusKm)),
      _showGround(std::move(showGround)),
      _mutex(xSemaphoreCreateMutex()) {}

void AdsbManager::start() {
    xTaskCreate(taskTramp, "adsb", 10240, this, 4, nullptr);
}

void AdsbManager::taskTramp(void* arg) {
    static_cast<AdsbManager*>(arg)->taskLoop();
}

void AdsbManager::taskLoop() {
    for (;;) {
        if (_ok && _ok()) fetchOnce();
        vTaskDelay(pdMS_TO_TICKS(kFetchIntervalMs));
    }
}

// Format `deg` with `decimals` fixed places WITHOUT printf %f — newlib's
// _dtoa_r has been seen to trap on this MCU. Integer maths only.
static void fmtFixed(char* buf, size_t n, double deg, int decimals) {
    long scale = 1;
    for (int i = 0; i < decimals; ++i) scale *= 10;
    long v = lround(deg * (double)scale);
    long ip = v / scale;
    long fp = v < 0 ? -(v % scale) : (v % scale);
    const char* sign = (v < 0 && ip == 0) ? "-" : "";
    snprintf(buf, n, "%s%ld.%0*ld", sign, ip, decimals, fp);
}

void AdsbManager::fetchOnce() {
    const double lat = _lat ? _lat() : 0.0;
    const double lon = _lon ? _lon() : 0.0;
    const double distNm = (_radiusKm ? (double)_radiusKm() : 20.0) / kKmPerNm;

    char latS[16], lonS[16], distS[16];
    fmtFixed(latS, sizeof(latS), lat, 6);
    fmtFixed(lonS, sizeof(lonS), lon, 6);
    fmtFixed(distS, sizeof(distS), distNm, 1);

    char url[160];
    snprintf(url, sizeof(url),
             "https://opendata.adsb.fi/api/v3/lat/%s/lon/%s/dist/%s",
             latS, lonS, distS);
    ESP_LOGI(TAG, "GET %s", url);

    // The ctx (~3 KB) and the scratch aircraft array (~3 KB) live in .bss, not
    // on this task's stack and not on the heap — the heap has to stay clear for
    // the TLS handshake.
    static StreamCtx ctx;
    static Aircraft  scratch[kMaxAircraft];
    ctx = StreamCtx{};
    ctx.out        = scratch;
    ctx.cap        = kMaxAircraft;
    ctx.showGround = _showGround && _showGround();

    esp_http_client_config_t cfg = {};
    cfg.url = url;
    cfg.timeout_ms = kRequestTimeoutMs;
    cfg.event_handler = httpEventCb;
    cfg.user_data = &ctx;
    cfg.crt_bundle_attach = esp_crt_bundle_attach;
    cfg.user_agent = "deskradar-clock/0.1 (github.com/v01dma1n; hobby ADS-B display)";

    esp_http_client_handle_t client = esp_http_client_init(&cfg);
    if (!client) {
        _online = false;
        return;
    }
    esp_err_t err = esp_http_client_perform(client);
    int status = esp_http_client_get_status_code(client);
    esp_http_client_cleanup(client);

    if (err != ESP_OK || status != 200 || !ctx.sawArray) {
        ESP_LOGW(TAG, "fetch failed err=%s status=%d sawArray=%d",
                 esp_err_to_name(err), status, (int)ctx.sawArray);
        _online = false;
        return;
    }

    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        memcpy(_list, scratch, ctx.count * sizeof(Aircraft));
        _count = ctx.count;
        xSemaphoreGive(_mutex);
    }
    _online = true;
    ESP_LOGI(TAG, "%u aircraft", (unsigned)ctx.count);
}

size_t AdsbManager::snapshot(Aircraft* out, size_t cap) const {
    size_t n = 0;
    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        n = _count < cap ? _count : cap;
        memcpy(out, _list, n * sizeof(Aircraft));
        xSemaphoreGive(_mutex);
    }
    return n;
}

size_t AdsbManager::count() const {
    size_t n = 0;
    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        n = _count;
        xSemaphoreGive(_mutex);
    }
    return n;
}

}  // namespace adsb
