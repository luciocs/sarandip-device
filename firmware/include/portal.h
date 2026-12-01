// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 The Sarandip Casa authors
#pragma once
// Setup portal (captive portal on the SoftAP "Sarandip-Setup"). See docs/device-setup.md.
#include <Adafruit_NeoPixel.h>
#include "cred_store.h"
#include "nvs_kv.h"

#ifndef SARANDIP_SETUP_SSID
#define SARANDIP_SETUP_SSID "Sarandip-Setup"
#endif
#ifndef SARANDIP_DEFAULT_BASE_URL
#define SARANDIP_DEFAULT_BASE_URL ""   // optional build-time default for the "Server URL" field (https://...)
#endif

// Runs the setup portal. Never returns: on success it stores the new credentials (atomically) and restarts; on
// inactivity (only when `existing` is not null) it restarts into normal mode with the old settings.
// The microphone, wake word and WebSocket are not running: this is called from setup() before they start.
// USB serial provisioning of the on-device claim code ("!claim XXXX-XXXX", write-once; "!claim?"). See claim_code.h.
bool claimSerialPoll(Kv &kv);

[[noreturn]] void portalRun(Adafruit_NeoPixel &ring, int leds, const DeviceCreds *existing, Kv &kv, const char *fwVersion, bool allowHttp);
