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
#include <string>

namespace adsb {
namespace {

const char* TAG = "adsb";
constexpr float kKmPerNm = 1.852f;
constexpr uint32_t kRequestTimeoutMs = 10000;
constexpr size_t kMaxBodyBytes = 64 * 1024;

esp_err_t httpEventCb(esp_http_client_event_t* evt) {
    if (evt->event_id == HTTP_EVENT_ON_DATA && evt->user_data) {
        auto* body = static_cast<std::string*>(evt->user_data);
        if (body->size() + evt->data_len <= kMaxBodyBytes) {
            body->append(static_cast<const char*>(evt->data), evt->data_len);
        }
    }
    return ESP_OK;
}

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

    std::string body;
    body.reserve(8 * 1024);

    esp_http_client_config_t cfg = {};
    cfg.url = url;
    cfg.timeout_ms = kRequestTimeoutMs;
    cfg.event_handler = httpEventCb;
    cfg.user_data = &body;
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

    if (err != ESP_OK || status != 200 || body.empty()) {
        ESP_LOGW(TAG, "fetch failed err=%s status=%d bytes=%u",
                 esp_err_to_name(err), status, (unsigned)body.size());
        _online = false;
        return;
    }

    cJSON* doc = cJSON_Parse(body.c_str());
    if (!doc) {
        ESP_LOGW(TAG, "JSON parse failed");
        _online = false;
        return;
    }

    const cJSON* ac = cJSON_GetObjectItemCaseSensitive(doc, "ac");
    const bool showGround = _showGround && _showGround();

    Aircraft tmp[kMaxAircraft];
    size_t n = 0;
    if (cJSON_IsArray(ac)) {
        const cJSON* plane = nullptr;
        cJSON_ArrayForEach(plane, ac) {
            if (n >= kMaxAircraft) break;
            const cJSON* jlat = cJSON_GetObjectItemCaseSensitive(plane, "lat");
            const cJSON* jlon = cJSON_GetObjectItemCaseSensitive(plane, "lon");
            if (!cJSON_IsNumber(jlat) || !cJSON_IsNumber(jlon)) continue;
            if (isGround(plane) && !showGround) continue;

            Aircraft& a = tmp[n];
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
            ++n;
        }
    }
    cJSON_Delete(doc);

    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        memcpy(_list, tmp, n * sizeof(Aircraft));
        _count = n;
        xSemaphoreGive(_mutex);
    }
    _online = true;
    ESP_LOGI(TAG, "%u aircraft", (unsigned)n);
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
