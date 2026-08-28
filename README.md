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

## Status — running on hardware (2026-08-28)

Flashed to the JCZN board. Boots STARTUP_ANIM → WiFi → NTP → **RUNNING_NORMAL**;
weather + ADS-B both fetch (ADS-B on its own task, logs the query URL); ~77 KB
free heap once both faces are built. Panel + boot text confirmed right-reading.
**Not yet eyeballed:** the two face visuals + crossfade + `mirror_x` on a true
cold boot. Set **Latitude / Longitude** in the portal as plain decimals
(`40.5798` / `-74.4116`) — the default is Schiphol.

| Working (on hardware) | Next |
|---|---|
| Boots to `RUNNING_NORMAL`, panel + boot text right-reading | eyeball the two face visuals + crossfade + flip |
| `showView()` clock⇄radar crossfade (`lv_scr_load_anim`) | verify `mirror_x` on a true cold boot (unplug/replug) |
| **Radar face** (`radar_face.cpp`) — grid, crosshairs, centre dot, N/S/E/W, scale label, pooled heading triangles + speed vectors + 3-colour decluttered tags, rim dots, **runway overlay** from the embedded DB | retune flip-dot cell geometry (`clock_theme.h`) on the panel |
| **Flip-dot clock face** (`flip_board.cpp` + `flipdot_font.cpp`) — 5×7 dot-matrix `HH:MM` (`lv_canvas`) with a per-cell left-to-right flip wipe, rotating info row, amber header + footer | sweep-line experiment; enclosure |
| Seconds ring — 60 dots, ONE custom-draw object per screen (was 60 `lv_obj` each) | |
| `AdsbManager` — `esp_http_client` + cJSON on **its own 10 KB task** (`opendata.adsb.fi/api/v3`) | |
| `WeatherManager` (OWM) — works; runs in `loop()` (bumped `APP_TASK_STACK` to 10 KB) | |
| Embedded airport DB (1166 airports / 1706 runways); `radar_range` / `radar_math` / `ViewController` | |

Both faces are ports of the visually-verified desktop prototype
(`radar_display.py` / `flip_board.py`, from `MatixYo/ESP32-Plane-Radar`); the
LVGL rendering itself hasn't been eyeballed on glass yet.

## Layout

```
main/
  main.cpp                              AppTask + DisplayTask (== TemporalAnomalyClock)
  deskradar_clock_app.{h,cpp}           BaseNtpClockApp + IWeatherClock
  deskradar_clock_preferences.{h,cpp}   NVS config (OWM, lat/lon decimal strings, airport, range, units, view, 24h)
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

Portal: join the `deskradar` AP → `http://192.168.4.1` (or the device's LAN IP
once it's on WiFi) → home WiFi + timezone; **Latitude / Longitude** as plain
decimals (`40.5798` / `-74.4116`); optionally airport ICAO, OWM key + city, range
preset (default is 15 km). Save → reboots → `RUNNING_NORMAL` → the two faces.

## Next steps

1. **Eyeball the faces** on the panel — flip-dot `HH:MM` + info row + seconds
   ring, radar grid + traffic + runways, the 5 s crossfade, the flip on the
   minute. Retune `clock_theme.h` cell geometry to taste.
2. Verify `mirror_x` on a genuine unplug/replug (an `idf.py flash` / EN reset is
   not a valid test — see CLAUDE.md).
3. sweep-line experiment (line + blip persistence — see the desktop prototype
   discussion).
4. 3D-print enclosure (link `print3d/` to `~/print3d/` per the portfolio rule).

### Implementation notes

- **Memory is tight.** Once both faces are built there's ~77 KB free heap (was
  37 KB before the diet). What made room: seconds ring → one custom-draw
  `lv_obj` per screen (not 60 `lv_obj` dots each); single 240×30 LVGL draw
  buffer (not double 240×40); `CONFIG_MBEDTLS_DYNAMIC_BUFFER` + CMN cert bundle
  + 4 KB OUT buffer. Don't undo these without checking the adsb.fi TLS
  handshake still succeeds.
- **Lat/lon are decimal-string prefs** (`"40.5798"`), parsed with `strtod` on
  read (the parse side is fine; only printf `%f` traps). The airport DB stays
  e7 ints.
- **No `%f` in `printf`** anywhere — newlib's `_dtoa_r` trapped (Breakpoint) on
  this MCU. `adsb_manager.cpp` formats the URL from integers (`fmtFixed`).
- **The ADS-B fetch is its own task** (`AdsbManager::start()`, 10 KB stack) —
  the TLS handshake overflowed the app loop's stack. The `Aircraft buf[64]` the
  app hands to the driver is `static` (3 KB off the app stack).
- **Radar** aircraft / runway / vector objects are full-screen (240×240)
  `lv_line`s with absolute points — fine at the 3 s cadence; tight bboxes only
  if ever faster. Triangles are chunky closed 3-point lines, not filled. Tags
  are one recolour-markup `lv_label` per slot (`#RRGGBB text#`).
- **Clock** flip wipe: a private ~33 ms `lv_timer` in `FlipBoard` redraws a row's
  `lv_canvas` per frame only while a cell is mid-flip, then stops. First draw
  after boot is instant.
- `RadarFace::update()` / `FlipBoard` timers run in the LVGL task context;
  transient arrays are `static` to keep the 7 KB LVGL task stack safe.
