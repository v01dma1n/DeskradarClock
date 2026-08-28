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

## Status — scaffold + radar face (2026-08-28)

`idf.py build` succeeds (~1.6 MB, 49% of the factory partition free).
**Build-verified only — no hardware attached yet.**

| Working | Stubbed / next |
|---|---|
| Project + 2 submodules + build files | **flip-dot `HH:MM` rendering** — `buildClockScreen()` still a plain label |
| App class, preferences, captive-portal fields | ADS-B fetch on its own task (currently on the app loop) |
| Panel + LVGL bring-up (`disp_driver_gc9a01_deskradar`) | 3-colour aircraft tags (single amber for now) |
| Boot/WiFi/NTP status text bridge → boot screen | on-hardware `mirror_x` / orientation check (needs a true cold boot) |
| `showView()` clock⇄radar crossfade (`lv_scr_load_anim`) | sweep-line experiment |
| **Radar face** (`radar_face.cpp`) — grid, crosshairs, centre dot, N/S/E/W, scale label, pooled heading triangles + speed vectors + tags (with declutter), beyond-ring rim dots, **runway overlay** from the embedded DB | |
| Seconds ring on both screens (incremental repaint — only the 1–2 dots that change per second) | |
| `radar_range` / `radar_math` (ported from `.reference/`) | |
| `AdsbManager` — `esp_http_client` + cJSON, `opendata.adsb.fi/api/v3` | |
| Embedded airport DB (1166 airports / 1706 runways) | |
| `ViewController` (mode + dwell) | |

The radar view is a direct port of the desktop prototype's `radar_display.py`
(itself ported from `MatixYo/ESP32-Plane-Radar`), which is visually verified —
but this LVGL port has not run on glass. The clock view is still a placeholder
plain-label `HH:MM` + rotating info row.

## Layout

```
main/
  main.cpp                              AppTask + DisplayTask (== TemporalAnomalyClock)
  deskradar_clock_app.{h,cpp}           BaseNtpClockApp + IWeatherClock
  deskradar_clock_preferences.{h,cpp}   NVS config (OWM, lat/lon x1e7, airport, range, units, view, 24h)
  deskradar_clock_access_point_manager  portal form rows
  disp_driver_gc9a01_deskradar.{h,cpp}  IDisplayDriver + panel + 3 screens + crossfade + seconds ring
  radar_face.{h,cpp}                   the radar view — static grid + pooled aircraft/runway objects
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

## Next steps

1. **Flash it** (`idf.py -p /dev/ttyACM0 flash monitor`) — first bring-up: portal
   → WiFi → NTP → boot text → the radar view with live traffic + EHAM/KEWR
   runways, crossfading to the placeholder clock every 5 s. Verify `mirror_x` on a
   true power-cycle; check heap headroom during the ADS-B fetch.
2. **flip-dot clock** — one `lv_canvas` per row, 5×7 dot glyphs (`flipdot_font`
   from the desktop prototype), left-to-right wipe on change. Replaces
   `buildClockScreen()`'s plain label.
3. 3-colour aircraft tags (callsign white / type amber / alt cyan) — 3 labels per
   slot or a `LV_TEXT_DECOR`-free rich label.
4. move the ADS-B fetch to its own FreeRTOS task (bounded blocking on the app
   loop is fine for bring-up, not for production).
5. sweep-line experiment (line + blip persistence — see the desktop prototype
   discussion).
6. 3D-print enclosure (link `print3d/` to `~/print3d/` per the portfolio rule).

### Radar-face notes for the next session

- Aircraft / runway / vector objects are full-screen (240×240) `lv_line`s with
  absolute points — simple, and fine at the 3 s ADS-B cadence (one full redraw
  per refresh). If anything there ever needs faster updates, switch to tight
  per-object bounding boxes (the TemporalAnomalyClock hand-lag lesson).
- Heading triangles are chunky closed 3-point lines, not filled (LVGL 9 has no
  cheap filled polygon). Reads fine at ~16 px; revisit with a rotated sprite if
  not.
- `RadarFace::update()` runs in the LVGL timer context — its transient arrays are
  `static` to keep the 7 KB LVGL task stack safe.
