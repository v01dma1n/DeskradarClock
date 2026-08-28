# DeskradarClock

ESP-IDF firmware for a round **GC9A01 240×240** LCD (JCZN "ESP32-2424S012"-style
board, ESP32-C3) that is both an **airport departure-board clock** and an
**ADS-B radar** — in normal mode it alternates the two every 5 s with a
crossfade.

Same portfolio line as [TemporalAnomalyClock](../../2_steady/TemporalAnomalyClock):
`BaseNtpClockApp` engine (ESP32NTPClock2) + captive portal (ESP32WiFi2), NTP-only
timekeeping, no external RTC.

Design was prototyped on the desktop first — `~/projects/0_incubator/deskradar`
(pygame). That prototype stays the design sandbox; confirmed looks get ported
here.

![clock](../../0_incubator/deskradar/docs/clock.png) ![radar](../../0_incubator/deskradar/docs/frame.png)

## Status — compiling scaffold (2026-08-28)

`idf.py build` succeeds (~1.54 MB, 51% of the factory partition free). What's
wired vs. stubbed:

| Working | Stubbed (`TODO` in the source) |
|---|---|
| Project + 2 submodules + build files | flip-dot `HH:MM` rendering — `buildClockScreen()` |
| App class, preferences, captive-portal fields | radar drawing (triangles / vectors / tags / rim dots / runways) — `buildRadarScreen()` |
| Panel + LVGL bring-up (`disp_driver_gc9a01_deskradar`) | grid as a generated background image (`scripts/gen_radar_bg.py`) |
| Boot/WiFi/NTP status text bridge → boot screen | ADS-B fetch on its own task (currently on the app loop) |
| `showView()` clock⇄radar crossfade (`lv_scr_load_anim`) | on-hardware mirror/orientation check (needs a true cold boot) |
| Seconds ring on both screens | |
| `radar_range` / `radar_math` (ported from `.reference/`) | |
| `AdsbManager` — `esp_http_client` + cJSON, `opendata.adsb.fi/api/v3` | |
| Embedded airport DB (1166 airports / 1706 runways) | |
| `ViewController` (mode + dwell) | |

The two placeholder screens currently show a plain-label `HH:MM` + info row and
rings + N/S/E/W + a plane count — enough to bring up the panel and test the
crossfade on hardware.

## Layout

```
main/
  main.cpp                              AppTask + DisplayTask (== TemporalAnomalyClock)
  deskradar_clock_app.{h,cpp}           BaseNtpClockApp + IWeatherClock
  deskradar_clock_preferences.{h,cpp}   NVS config (OWM, lat/lon x1e7, airport, range, units, view, 24h)
  deskradar_clock_access_point_manager  portal form rows
  disp_driver_gc9a01_deskradar.{h,cpp}  IDisplayDriver + panel + 3 screens + crossfade
  radar_range.{h,cpp}   radar_math.{h,cpp}   ported from .reference/ESP32-Plane-Radar
  radar_theme.h   clock_theme.h              ported from the desktop prototype
  view_controller.{h,cpp}              5s/5s + dwell
  adsb_manager.{h,cpp}                 live traffic
  large_airports_data.cpp + .h         embedded, copied from the reference firmware
components/
  esp32_ntp_clock   -> ESP32NTPClock2   (submodule)
  esp32_wifi        -> ESP32WiFi2       (submodule)
```

LVGL / `esp_lcd_gc9a01` / `esp_lvgl_port` come in as managed components via
`main/idf_component.yml` — the display driver is app-local this time (unlike
TemporalAnomalyClock's, which lives in the shared ESP32NTPClockDrivers2).

## Build

```sh
git submodule update --init --recursive
. ~/esp/esp-idf/export.sh
idf.py set-target esp32c3
idf.py build
idf.py -p /dev/ttyACM0 flash monitor
```

First on-hardware bring-up to check: portal (`deskradar` AP → `http://192.168.4.1`)
→ WiFi → NTP → boot text on the panel → the two placeholder screens crossfading
every 5 s. Verify `mirror_x` on a true power-cycle (see CLAUDE.md).

## Next steps (port order)

1. `scripts/gen_radar_bg.py` → a 240×240 RGB565 grid background image; radar
   screen draws it, then pooled `lv_line` triangles + speed vectors + `lv_label`
   tags for aircraft, then rim dots, then `runway_overlay` lines.
2. flip-dot clock: one `lv_canvas` per row, 5×7 dot glyphs, left-to-right wipe on
   change.
3. move the ADS-B fetch to its own FreeRTOS task.
4. sweep-line experiment (line + blip persistence — see the desktop prototype
   discussion).
5. 3D-print enclosure (link `print3d/` to `~/print3d/` per the portfolio rule).
