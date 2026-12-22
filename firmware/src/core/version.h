// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#pragma once

#include <Arduino.h>

// OWLY_COMMIT and OWLY_OFFICIAL are written by tools/embed_bridge.py. Another build system (ESP-IDF, the
// Arduino IDE) may not run it: the build is then a community build of an unknown commit, and still compiles.
#if defined(__has_include) && __has_include("core/build_info.h")
#include "core/build_info.h"
#else
#define OWLY_COMMIT "unknown"
#define OWLY_OFFICIAL 0
#endif

extern const char* bootReason;  // why the device last restarted

#define OWLY_VERSION "1.1.0"
#define OWLY_AUTHOR "Sumit (vilaksh01)"
#define OWLY_REPO "https://github.com/vilaksh01/Owly-Bot"
// Printed at start-up and by /api/status, so it is in every build and every bug report.
#define OWLY_SIGNATURE "Owly " OWLY_VERSION " by " OWLY_AUTHOR ", " OWLY_REPO

#define OWLY_BUILD (OWLY_OFFICIAL ? "Official release " OWLY_COMMIT : "Community build " OWLY_COMMIT)
