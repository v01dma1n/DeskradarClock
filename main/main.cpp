// main.cpp — ESP-IDF entry point for DeskradarClock.
//
// Task layout (single-core ESP32-C3):
//   AppTask     — setup() + loop(): WiFi, NTP, portal, FSM, weather, ADS-B.
//   DisplayTask — pumps DisplayManager::update() at ~5 Hz so the
//                 boot/status text keeps refreshing while AppTask is
//                 blocked inside activateAccessPoint()'s portal loop.
//                 The clock/radar faces run off their own LVGL timers in
//                 the display driver once shown, so 5 Hz is plenty here.
// Mirrors TemporalAnomalyClock's main.cpp.

#include "deskradar_clock_app.h"
#include "logging.h"

#include "nvs_flash.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// The weather TLS handshake (engine WeatherManager) runs synchronously in
// loop() — bumped from 8192 for headroom. The ADS-B fetch has its own task.
static constexpr int APP_TASK_STACK = 10240;
static constexpr int APP_TASK_PRIO  = 5;

static constexpr int DISPLAY_TASK_STACK = 4096;
static constexpr int DISPLAY_TASK_PRIO  = 4;

static void displayTask(void* /*pvParameters*/) {
    DeskradarClockApp& app = DeskradarClockApp::getInstance();
    DisplayManager& dm = app.getClock();
    for (;;) {
        dm.update();
        vTaskDelay(pdMS_TO_TICKS(200));
    }
}

static void appTask(void* /*pvParameters*/) {
    auto& app = DeskradarClockApp::getInstance();
    app.setup();

    xTaskCreate(displayTask, "DisplayTask", DISPLAY_TASK_STACK, nullptr,
                DISPLAY_TASK_PRIO, nullptr);

    for (;;) {
        app.loop();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

extern "C" void app_main(void) {
    LOGINF(">>> DeskradarClock booting");

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES ||
        err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ESP_ERROR_CHECK(nvs_flash_init());
    } else {
        ESP_ERROR_CHECK(err);
    }

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    xTaskCreate(appTask, "AppTask", APP_TASK_STACK, nullptr, APP_TASK_PRIO, nullptr);

    LOGINF(">>> tasks running; app_main returning to idle");
}
