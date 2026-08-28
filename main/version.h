#pragma once

// APP_DATE is the design/branding year shown on the boot splash — not a
// build version, doesn't need to track commits.
#define APP_NAME   "Deskradar Clock"
#define APP_AUTHOR "v01dma1n"
#define APP_DATE   "2026-08-28"

// Firmware version is NOT hand-maintained here. ESP-IDF stamps every
// build with a git-describe string (CONFIG_APP_PROJECT_VER_FROM_CONFIG
// left unset, the default), read at runtime via
// esp_app_get_description()->version and shown as a small boot-screen
// footer. Tag milestones (`git tag v1.0.0`) so it reads clean instead of
// a bare commit hash. This convention is per-project — see
// TemporalAnomalyClock's CLAUDE.md where it started.
