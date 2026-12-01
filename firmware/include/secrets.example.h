// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 The Sarandip Casa authors
//
// This firmware compiles NO secrets. Wi-Fi credentials, the server URL and the device token are entered on the
// setup page (captive portal) and kept in NVS on the device. Nothing in the source tree includes this file.
//
// It exists only as a reminder: if you keep private build settings, put them in platformio_override.ini or in a
// file named include/secrets.h (both are in .gitignore) and never commit them. Public build-time options are
// documented in platformio.ini (e.g. SARANDIP_DEFAULT_BASE_URL, SARANDIP_SETUP_SSID_SUFFIX).
#pragma once
