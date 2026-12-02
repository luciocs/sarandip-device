// SPDX-License-Identifier: Apache-2.0
// Host test: device profile (pins, embedded wake model defaults, ambient listening locked off, config keys).
//   tools/run_host_tests.sh
#include "device_profile.h"
#include "mic_config.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int g_fail = 0;
static void expect(bool c, const char *m) { if (!c) { fprintf(stderr, "FAIL %s\n", m); g_fail++; } }

int main() {
  expect(strcmp(wakeModelName(), WAKE_MODEL_NAME) == 0, "embedded model id from the build");
  expect(DEVICE_WAKE_CUTOFF > 0.5f && DEVICE_WAKE_CUTOFF < 1.0f && DEVICE_WAKE_WINDOW >= 1, "manifest operating point");
  expect(strcmp(modelNameFor(WAKE_MODEL_NAME, "", false), WAKE_MODEL_NAME) == 0, "wake_word = embedded id keeps it");
  expect(strcmp(modelNameFor("other", "other", false), WAKE_MODEL_NAME) == 0, "unverified model never replaces the embedded one");
  expect(strcmp(modelNameFor("", "custom_wake_r1", true), "custom_wake_r1") == 0, "published + md5-verified model is used");
  expect(!modelIdOk("Hey There") && !modelIdOk("a,b") && modelIdOk("okay_nabu"), "model id charset");
  expect(displayIsModelId(WAKE_MODEL_NAME) && !displayIsModelId("Hey Jarvis"), "display label is not a model id");
  expect(BOARD_PIN_MIC_SCK == 5 && BOARD_PIN_MIC_WS == 6 && BOARD_PIN_MIC1_SD == 4, "mic: SCK 5, WS 6, SD 4");
  expect(BOARD_PIN_AMP_BCLK == 11 && BOARD_PIN_AMP_LRC == 10 && BOARD_PIN_AMP_DIN == 12 && BOARD_PIN_AMP_SD == 13, "amp pins");
  expect(BOARD_PIN_RING == 8 && BOARD_PIN_MUTE == 9 && BOARD_PIN_BOOT == 0, "LED 8, mute 9, BOOT 0");
  expect(micModeFor(1, true, 2) == 0 && micsInUse(1, false) == 1, "1 mic, no averaging");
  // Ambient listening locked off: unconfigured, key missing, and server asking to turn it on.
  expect(PROFILE_AMBIENT_LOCKED_OFF && !ambientDefaultOn(), "ambient off by default");
  expect(!listenPolicyUnconfigured().ambientOn, "no /bloco/config: ambient off");
  expect(!ambientAfterConfigProfile(false, true, "on", false, 0), "ambient_listen on is ignored");
  expect(!ambientAfterConfigProfile(true, false, "", true, 1), "ambient_enabled 1 is ignored");
  expect(!ambientAfterConfigProfile(true, true, "listen", true, 1), "stock build: no key can opt in (see test_ambient_policy.cpp)");
  // Base URL classes.
  expect(classifyDeviceBase("https://voice.example.workers.dev", false) == DEVICE_BASE_HTTPS, "https base");
  expect(classifyDeviceBase("http://192.168.0.10:8787", false) == DEVICE_BASE_REJECT, "http refused in release builds");
  expect(classifyDeviceBase("http://192.168.0.10:8787", true) == DEVICE_BASE_HTTP, "http allowed in dev builds");
  if (g_fail) { fprintf(stderr, "%d failed\n", g_fail); return 1; }
  printf("ok test_device_profile\n");
  return 0;
}
