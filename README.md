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

## Status — both faces built (2026-08-28)

`idf.py build` succeeds (~1.6 MB, 49% of the factory partition free).
**Build-verified only — no hardware attached yet.**

| Working | Next |
|---|---|
| Project + 2 submodules + build files | flash + on-hardware bring-up (`mirror_x` on a true cold boot) |
| App class, preferences, captive-portal fields | ADS-B fetch on its own task (currently synchronous on the app loop) |
| Panel + LVGL bring-up (`disp_driver_gc9a01_deskradar`) | retune flip-dot cell geometry (clock_theme.h) on the real panel |
| Boot/WiFi/NTP status text bridge → boot screen | 3-colour aircraft tags (single amber for now) |
| `showView()` clock⇄radar crossfade (`lv_scr_load_anim`) | sweep-line experiment |
| **Radar face** (`radar_face.cpp`) — grid, crosshairs, centre dot, N/S/E/W, scale label, pooled heading triangles + speed vectors + tags (decluttered), beyond-ring rim dots, **runway overlay** from the embedded DB | |
| **Flip-dot clock face** (`flip_board.cpp` + `flipdot_font.cpp`) — 5×7 dot-matrix `HH:MM` (`lv_canvas`) with a **left-to-right flip wipe** on digit change (staggered per cell), rotating info row (temp / humidity / date / plane count), amber header + footer | |
| Seconds ring on both screens (incremental repaint — only the 1–2 dots that change per second) | |
| `radar_range` / `radar_math` (ported from `.reference/`) | |
| `AdsbManager` — `esp_http_client` + cJSON, `opendata.adsb.fi/api/v3` | |
| Embedded airport DB (1166 airports / 1706 runways) | |
| `ViewController` (mode + dwell) | |

Both faces are ports of the visually-verified desktop prototype
(`radar_display.py` / `flip_board.py`, themselves from `MatixYo/ESP32-Plane-Radar`)
but this LVGL port has not run on glass.

## Layout

```
main/
  main.cpp                              AppTask + DisplayTask (== TemporalAnomalyClock)
  deskradar_clock_app.{h,cpp}           BaseNtpClockApp + IWeatherClock
  deskradar_clock_preferences.{h,cpp}   NVS config (OWM, lat/lon x1e7, airport, range, units, view, 24h)
  deskradar_clock_access_point_manager  portal form rows
  disp_driver_gc9a01_deskradar.{h,cpp}  IDisplayDriver + panel + 3 screens + crossfade + seconds ring
  radar_face.{h,cpp}                   the radar view — static grid + pooled aircraft/runway objects
  flip_board.{h,cpp}  flipdot_font.{h,cpp}   the clock view — dot-matrix HH:MM + info row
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
   → WiFi → NTP → boot text → the two faces crossfading every 5 s, radar with
   live traffic + runways, clock flipping on the minute. Verify `mirror_x` on a
   true power-cycle; watch heap headroom during the ADS-B fetch; retune the
   flip-dot cell geometry (`clock_theme.h`) against the real panel.
2. 3-colour aircraft tags (callsign white / type amber / alt cyan) — 3 labels per
   pool slot.
3. move the ADS-B fetch to its own FreeRTOS task (bounded blocking on the app
   loop is fine for bring-up, not for production).
4. sweep-line experiment (line + blip persistence — see the desktop prototype
   discussion).
5. 3D-print enclosure (link `print3d/` to `~/print3d/` per the portfolio rule).

### Notes for the next session

- **Radar** aircraft / runway / vector objects are full-screen (240×240)
  `lv_line`s with absolute points — fine at the 3 s ADS-B cadence (one full
  redraw per refresh); tight per-object bounding boxes only if it ever needs to
  be faster (the TemporalAnomalyClock hand-lag lesson). Heading triangles are
  chunky closed 3-point lines, not filled.
- **Clock** flip wipe: a private ~33 ms `lv_timer` in `FlipBoard` redraws a row's
  `lv_canvas` per frame *only while a cell is mid-flip*, then stops. Each cell's
  wipe is a column-by-column split (`progress * cellWidth`), staggered by
  `kFlipCellStaggerMs`. First draw after boot is instant (no flip).
- Both `RadarFace::update()` and `FlipBoard`'s timers run in the LVGL task
  context; transient arrays are `static` to keep the 7 KB LVGL task stack safe.
