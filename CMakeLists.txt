# DeskradarClock — ESP-IDF top-level project file.
#
# Expects ESP-IDF >= 5.1.
# Build:
#   idf.py set-target esp32c3
#   idf.py menuconfig     (WiFi, partition table, etc. under "DeskradarClock")
#   idf.py build flash monitor
#
# Two submodules under components/: the NTP-clock engine (ESP32NTPClock2,
# which re-exports the WiFi/portal layer from ESP32WiFi2) and ESP32WiFi2
# itself. The GC9A01 display driver is app-local in main/ this time (see
# main/disp_driver_gc9a01_deskradar.h) — LVGL / esp_lcd_gc9a01 come in as
# managed components via main/idf_component.yml, not through
# ESP32NTPClockDrivers2 like TemporalAnomalyClock did.

cmake_minimum_required(VERSION 3.16)

set(EXTRA_COMPONENT_DIRS "${CMAKE_SOURCE_DIR}/components")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(DeskradarClock)
