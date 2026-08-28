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
- Lat/lon are stored as int32 degrees x 1e7 (`PREF_INT`) — matches the
  reference firmware + the embedded airport DB, avoids a float pref type.

## Ported code — provenance
`radar_range.{h,cpp}`, `radar_math.{h,cpp}`, `large_airports_data.*`,
`adsb_manager` logic are ported from
`~/projects/0_incubator/deskradar/.reference/ESP32-Plane-Radar/` (the
`MatixYo/ESP32-Plane-Radar` firmware). `radar_theme.h` / `clock_theme.h`
are ported from the desktop prototype's `*_theme.py`. Keep the constants
in sync with the prototype when its design changes.

## Stubbed — what to build next
- `DispDriverGc9a01Deskradar::buildClockScreen()` — flip-dot rendering
  (5x7 dot glyphs, `lv_canvas` per row, left-to-right wipe). Currently a
  plain HH:MM label + rotating info label.
- The radar view (`radar_face.cpp`) IS built — grid, pooled heading
  triangles / speed vectors / tags (decluttered), rim dots, runway
  overlay from the embedded DB. Not yet run on glass. Aircraft objects
  are full-screen `lv_line`s (fine at the 3s ADS-B cadence; tight bboxes
  if ever faster). Tags are single-colour for now.
- ADS-B fetch is synchronous on the app loop (10s timeout) — move to its
  own task before production.
- Seconds ring repaints incrementally (only the 1-2 dots that change per
  second) — do NOT revert to redrawing all 60 per tick.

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
