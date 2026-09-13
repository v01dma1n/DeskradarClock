# DeskradarClock — agent instructions

## Project
ESP-IDF firmware for a round GC9A01 240x240 LCD that alternates an
airport departure-board **clock** (flip-dot HH:MM, weather/date/plane
info row) and an **ADS-B radar** every 5 s. Same engine/portal/board as
TemporalAnomalyClock. The design was prototyped in
`~/projects/0_incubator/deskradar` (pygame) — that repo is the design
sandbox, this one is the firmware. Port confirmed looks from there.

## Hardware
- ESP32-C3-MINI-1U + 1.28" round GC9A01, "ESP32-2424S012"-style JCZN
  clone. Pin map (in `main/disp_driver_gc9a01_deskradar.cpp`): SCLK=6,
  MOSI=7, CS=10, DC=2, no dedicated RST, BL=3.
- Serial: /dev/ttyACM0 (not connected as of the scaffold; adjust).
- **No dedicated RST line.** GC9A01 modules on this board have been seen
  to latch a wrong mirror bit on some true cold power-ons (see
  TemporalAnomalyClock's CLAUDE.md — confirmed across 4 real
  power-cycles, not flaky). `disp_cfg.rotation.mirror_x = true` is the
  setting TAC landed on; re-verify on this unit's first genuine
  unplug/replug boot. An `idf.py flash` / EN reset does NOT power-cycle
  the panel and is not a valid test.

## Build / flash loop
Run from repo root. `git submodule update --init --recursive` once.

    . ~/esp/esp-idf/export.sh
    idf.py set-target esp32c3      # first time
    idf.py build
    idf.py -p /dev/ttyACM0 flash

`idf.py monitor` needs an interactive TTY (not available from an agent
shell). Copy MoodWhisperer's `tools/serial_capture.py` if a boot log
capture is ever needed.

Stale clangd/IDE diagnostics ("ESP32NTPClock.h not found", int32_t
unknown, etc.) appear after every edit — the IDE has no IDF include
paths. `idf.py build` (ninja) is authoritative.

## Outside-model review
Before a change lands, get a critique from a *different* model:
`scripts/ai-review.sh --last` (or `/critique` in Claude Code). It sends
the diff + this file + `sdkconfig.defaults` to Gemini against the
checklist in `scripts/ai-review-rubric.md`. Details in `docs/ai-review.md`.
When a new hardware gotcha lands below, add a matching check to the rubric.

## Architecture
- `deskradar_clock_app` : `BaseNtpClockApp` + `IWeatherClock`, mirrors
  `TemporalAnomalyClockApp` 1:1 (singleton, `_prefs`/`_apManager` wired
  in ctor, `setupHardware()` pushes prefs into the driver, `loop()`
  pumps weather + ADS-B + the view rotation).
- The engine's character-grid boot/WiFi/NTP status is bridged onto a
  boot-screen `lv_label` (`setChar`/`writeDisplay` → `_statusBuf` →
  `onUiTick()`), exactly like TAC's driver.
- All cross-task work funnels through one LVGL timer `_uiTimer`
  (`onUiTick`): setters only write plain members + dirty flags, so they
  need no `lvgl_port` lock. `begin()` is the only other place that locks.
- Two content screens (`_clockScreen` / `_radarScreen`), crossfaded with
  `lv_scr_load_anim(..., LV_SCR_LOAD_ANIM_FADE_ON, 250, ...)`.
- Lat/lon are **decimal-degree string** prefs (`"52.3676"`), `strtod`-parsed
  on read (`DeskradarClockPreferences::lat()/lon()`). Was int32 e7 —
  awful portal UX (type a 9-digit number). The airport DB stays e7.
- `wifiDisconnectIdle()` is hardcoded `false` in `DeskradarClockApp`
  (`main/deskradar_clock_app.h`), overriding `BaseNtpClockApp`'s
  prefs-backed default (see ESP32NTPClock2's WiFi idle policy). This app
  polls weather + ADS-B continuously in `loop()`, so it needs the WiFi
  association kept up, not dropped between hourly NTP resyncs like a
  display-only clock. The portal's "disconnect between syncs" checkbox is
  removed for this app (`DeskradarClockAccessPointManager::initializeFormFields()`)
  since it would be silently ignored.

## Ported code — provenance
`radar_range.{h,cpp}`, `radar_math.{h,cpp}`, `large_airports_data.*`,
`adsb_manager` logic are ported from
`~/projects/0_incubator/deskradar/.reference/ESP32-Plane-Radar/` (the
`MatixYo/ESP32-Plane-Radar` firmware). `radar_theme.h` / `clock_theme.h`
are ported from the desktop prototype's `*_theme.py`. Keep the constants
in sync with the prototype when its design changes.

## Faces — both built (radar_face.cpp, flip_board.cpp)
- **Radar** (`radar_face.cpp`): grid + pooled heading triangles / speed
  vectors / decluttered tags, rim dots, runway overlay from the embedded
  DB. Aircraft objects are full-screen `lv_line`s (fine at the 3s ADS-B
  cadence; tight bboxes if ever faster). Triangles are chunky closed
  3-point lines, not filled. Tags = one recolour-markup `lv_label` per
  slot (`lv_label_set_recolor(true)` + `#RRGGBB text#`), callsign white /
  type amber / alt cyan.
- **Clock** (`flip_board.cpp` + `flipdot_font.cpp`): 5x7 dot-matrix
  `HH:MM` and a rotating info row on two `lv_canvas`es (static ~21KB
  buffers). A cell whose target changes does a left-to-right flip wipe
  (column-by-column split, staggered per cell) driven by a private
  ~33ms `lv_timer` that does nothing while every cell is settled. First
  draw after boot is instant. Header/footer are plain amber labels.
- Seconds ring = 60 dots drawn by ONE custom `LV_EVENT_DRAW_MAIN`
  callback per screen (`secRingDrawCb`); `paintSecondsRing` invalidates
  only the 1-2 dot areas that change per second. Was 60 `lv_obj` dots ×2
  screens — ~20 KB of heap, which broke the adsb.fi TLS handshake.
- **Runs on hardware** (2026-08-28): boots to RUNNING_NORMAL, weather +
  ADS-B both fetch, ~77 KB free heap once both faces are built.

## Hardware-bring-up gotchas (learned the hard way, 2026-08-28)
- **No `%f` in printf** — newlib `_dtoa_r` traps (Breakpoint panic) on
  this MCU. `adsb_manager.cpp::fmtFixed` formats coords from integers.
- **The ADS-B fetch has its own 10 KB task** (`AdsbManager::start()`) —
  a TLS handshake overflowed the 8 KB app loop stack. `APP_TASK_STACK`
  bumped to 10240 for the (engine) weather fetch which still runs in
  `loop()`. The `Aircraft buf[64]` the app snapshots into is `static`.
- **Don't buffer the ADS-B response body.** A busy metro area (~20 NM =
  30+ aircraft, tens of KB) made `std::string body` double its capacity
  past the largest free heap block → `operator new` fails → with
  exceptions off that's a straight `abort()`. `adsb_manager.cpp` now
  streams the bytes through a brace-matching state machine in the HTTP
  event cb and `cJSON_Parse`es each `ac[]` element on its own (peak ~1
  aircraft object). `StreamCtx` + scratch array are `static` (.bss, off
  both stack and heap). Confirmed on hardware 2026-08-28.
- **Memory diet to fit the TLS handshake** (~40 KB peak): seconds-ring
  arc (above), single 240x30 LVGL draw buffer (not double 240x40),
  `CONFIG_MBEDTLS_DYNAMIC_BUFFER=y`, CMN (not FULL) cert bundle,
  `CONFIG_MBEDTLS_SSL_OUT_CONTENT_LEN=4096`. Don't undo without
  re-checking the fetch.
- `CONFIG_LV_USE_CLIB_MALLOC=y` — LVGL from the system heap.
- Panel + boot text confirmed right-reading; face visuals + `mirror_x`
  on a true cold boot still to be eyeballed.

## What to build next
- Eyeball the face visuals; retune `clock_theme.h` on the panel.
- sweep-line experiment; enclosure.

## Conventions (from TemporalAnomalyClock)
- Base class names (BaseConfig, BaseNtpClockApp, IDisplayDriver, ...)
  mirror the Arduino ESP32NTPClock library — preserve them.
- Firmware version rides ESP-IDF's git-describe stamp, not a hand
  counter (see `main/version.h`). Tag milestones: `git tag v1.0.0`;
  push tags separately (`git push origin <tag>`).
- Submodules: commit inside each submodule first, then the parent.
- Comments/logs: casual, specific voice. No emoji, no marketing words.

## Do not
- Don't propose speculative display-driver register/timing changes
  without a plan to verify on real hardware across multiple genuine
  power-cycles.
- Don't touch `.git/` or rewrite history.
- Don't run `idf.py fullclean` unless a build is genuinely broken.
