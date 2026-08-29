# DeskradarClock

ESP-IDF firmware for a round **GC9A01 240×240** LCD (JCZN "ESP32-2424S012"-style
board, ESP32-C3) that is both an **airport departure-board clock** and an
**ADS-B radar** — in normal mode it alternates the two (10 s clock, 5 s radar)
with a crossfade.

Same portfolio line as
[TemporalAnomalyClock](https://github.com/v01dma1n/TemporalAnomalyClock):
`BaseNtpClockApp` engine (ESP32NTPClock2) + captive portal (ESP32WiFi2), NTP-only
timekeeping, no external RTC.

Design was prototyped on the desktop first (pygame). That prototype stays the
design sandbox; confirmed looks get ported here.

<p align="center">
  <img src="docs/deskradar.jpg" alt="DeskradarClock running the radar face, in a stand-in printed enclosure" width="440">
</p>
<p align="center">
  <img src="docs/deskradar-clock.jpg" alt="Flip-dot clock face — HH:MM, plane count, KEWR header" width="300">
  &nbsp;&nbsp;
  <img src="docs/deskradar-radar.jpg" alt="Radar face close-up — grid, traffic tags, 15 km range" width="300">
</p>

## Status — running on hardware (2026-08-29)

Flashed to the JCZN board. Boots STARTUP_ANIM → WiFi → NTP → **RUNNING_NORMAL**;
weather + ADS-B both fetch (ADS-B on its own task, logs the query URL); ~60 KB
free heap once both faces are built. Panel + boot text right-reading, `mirror_x`
verified on a true unplug/replug cold boot, both faces eyeballed on glass
(photos above — the enclosure there is a temporary stand-in). Set **Latitude /
Longitude** in the portal as plain decimals (`52.3676` / `4.9041`) — the default
is Schiphol.

| Working (on hardware) | Next |
|---|---|
| Boots to `RUNNING_NORMAL`, panel + boot text right-reading, `mirror_x` correct | confirm the clock⇄radar crossfade on the panel |
| **Flip-dot clock face** (`flip_board.cpp` + `flipdot_font.cpp`) — 5×7 dot-matrix `HH:MM` (`lv_canvas`), per-cell left-to-right flip wipe, info row that flip-sweeps across on each change, amber header + footer | sweep-line experiment |
| **Radar face** (`radar_face.cpp`) — grid, crosshairs, centre dot, N/S/E/W, scale label, pooled heading triangles + speed vectors + 3-colour decluttered tags, rim dots, **runway overlay** from the embedded DB | design the enclosure |
| `showView()` clock⇄radar crossfade (`lv_scr_load_anim`) | |
| Seconds ring — 60 dots, ONE custom-draw object per screen (was 60 `lv_obj` each) | |
| `AdsbManager` — `esp_http_client` + cJSON on **its own 10 KB task** (`opendata.adsb.fi/api/v3`), streaming JSON parse | |
| `WeatherManager` (OWM) — works; runs in `loop()` (bumped `APP_TASK_STACK` to 10 KB) | |
| Embedded airport DB (1166 airports / 1706 runways); `radar_range` / `radar_math` / `ViewController` | |

Both faces are ports of the desktop prototype (`radar_display.py` /
`flip_board.py`, itself from `MatixYo/ESP32-Plane-Radar`), now both verified on
glass.

<p align="center">
  <img src="docs/clock.png" alt="Desktop prototype — clock face" width="180">
  &nbsp;&nbsp;
  <img src="docs/frame.png" alt="Desktop prototype — radar face" width="180">
  <br><em>the pygame prototype the layouts come from</em>
</p>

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
  view_controller.{h,cpp}              10s clock / 5s radar dwell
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
decimals (`52.3676` / `4.9041`); optionally airport ICAO, OWM key + city, range
preset (default is 15 km). Save → reboots → `RUNNING_NORMAL` → the two faces.

## Next steps

1. Confirm the clock⇄radar crossfade on the panel. (Both faces, the info-row
   flip sweep, and `mirror_x` on a genuine cold boot are done.)
2. sweep-line experiment (line + blip persistence — see the desktop prototype
   discussion).
3. Design a proper enclosure (the one in the photos is a temporary stand-in).

### Implementation notes

- **Memory is tight.** Once both faces are built there's ~60 KB free heap, min
  ~53 KB, largest block ~39 KB (was 37 KB free before the diet; the bigger
  flip-dot digit canvas cost ~8 KB back, and the `onUiTick` aircraft snapshot
  buffer another ~3 KB). What made room: seconds ring →
  one custom-draw `lv_obj` per screen (not 60 `lv_obj` dots each); single 240×30
  LVGL draw buffer (not double 240×40); `CONFIG_MBEDTLS_DYNAMIC_BUFFER` + CMN
  cert bundle + 4 KB OUT buffer. Don't undo these without checking the adsb.fi
  TLS handshake still succeeds.
- **Lat/lon are decimal-string prefs** (`"52.3676"`), parsed with `strtod` on
  read (the parse side is fine; only printf `%f` traps). The airport DB stays
  e7 ints.
- **No `%f` in `printf`** anywhere — newlib's `_dtoa_r` trapped (Breakpoint) on
  this MCU. `adsb_manager.cpp` formats the URL from integers (`fmtFixed`).
- **The ADS-B fetch is its own task** (`AdsbManager::start()`, 10 KB stack) —
  the TLS handshake overflowed the app loop's stack. The `Aircraft buf[64]` the
  app hands to the driver is `static` (3 KB off the app stack).
- **Don't buffer the ADS-B response.** A busy metro area is tens of KB; a
  growing `std::string` doubles past the largest free block and (exceptions
  off) that's a straight `abort()`. `adsb_manager.cpp` streams bytes through a
  brace-matcher in the HTTP event cb and `cJSON_Parse`s each `ac[]` element
  alone; `StreamCtx` + scratch are `static` (.bss).
- **Radar** aircraft / runway / vector objects are full-screen (240×240)
  `lv_line`s with absolute points — fine at the 3 s cadence; tight bboxes only
  if ever faster. Triangles are chunky closed 3-point lines, not filled. Tags
  are one recolour-markup `lv_label` per slot (`#RRGGBB text#`).
- **Clock** flip wipe: a private ~33 ms `lv_timer` in `FlipBoard` redraws a row's
  `lv_canvas` per frame only while a cell is mid-flip, then stops. First draw
  after boot is instant. Flip timing is per-row (`Row::rippleMs`/`staggerMs`):
  HH:MM flips quick and tight (180/25 ms); the info row uses 90/70 ms so the
  flip front visibly sweeps left-to-right on each change instead of blinking.
- `RadarFace::update()` / `FlipBoard` timers run in the LVGL task context;
  transient arrays are `static` to keep the 7 KB LVGL task stack safe.
- **`setAircraft()` is the one locked setter.** It's called from AppTask (prio 5)
  while `onUiTick` reads the array from the LVGL DisplayTask (prio 4) on the same
  core — a mid-copy preempt would tear it. The `memcpy` is bracketed with
  `vTaskSuspendAll()`/`xTaskResumeAll()`; `onUiTick` snapshots into a `static`
  buffer under the same freeze, then runs the radar layout on the copy.
