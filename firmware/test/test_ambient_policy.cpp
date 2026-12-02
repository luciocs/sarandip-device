// SPDX-License-Identifier: Apache-2.0
// Host test: ambient listening opt-in, capture gating (mute / pause) and the always-visible indicator.
// Compiled as an ambient-capable build; test_device_profile.cpp covers the default (locked) build.
//   tools/run_host_tests.sh
#define SARANDIP_AMBIENT_ALLOWED 1
#include "ambient_indicator.h"
#include "device_profile.h"

#include <stdio.h>

static int g_fail = 0;
static void expect(bool c, const char *m) { if (!c) { fprintf(stderr, "FAIL %s\n", m); g_fail++; } }

int main() {
  // Allowed by the build, but never on by itself.
  expect(!PROFILE_AMBIENT_LOCKED_OFF, "ambient-capable build");
  expect(!ambientDefaultOn(), "off at boot");
  expect(!listenPolicyUnconfigured().ambientOn, "no config: off");

  // Explicit opt-in: only "on" (any case) or ambient_enabled == 1.
  expect(ambientAfterConfigProfile(false, true, "on", false, 0), "ambient_listen on opts in");
  expect(ambientAfterConfigProfile(false, true, "ON", false, 0), "case does not matter");
  expect(ambientAfterConfigProfile(false, false, "", true, 1), "ambient_enabled 1 opts in");
  expect(!ambientAfterConfigProfile(true, true, "off", false, 0), "off turns it off");
  expect(!ambientAfterConfigProfile(false, true, "listen", false, 0), "other tokens do not opt in");
  expect(!ambientAfterConfigProfile(false, true, "true", false, 0), "'true' does not opt in");
  expect(!ambientAfterConfigProfile(false, true, "", false, 0), "empty does not opt in");
  expect(!ambientAfterConfigProfile(true, false, "", true, 0), "ambient_enabled 0 turns it off");
  expect(!ambientAfterConfigProfile(false, false, "", true, 2), "only 1 opts in");
  expect(!ambientAfterConfigProfile(false, false, "", false, 0), "no keys: stays off");
  expect(ambientAfterConfigProfile(true, false, "", false, 0), "partial update without keys keeps the current value");

  // Capture needs the opt-in and neither mute nor pause.
  expect(ambientCaptureAllowed(true, false, false, true), "opted in, idle: capture");
  expect(!ambientCaptureAllowed(false, false, false, true), "not opted in: no capture");
  expect(!ambientCaptureAllowed(true, true, false, true), "muted: no capture");
  expect(!ambientCaptureAllowed(true, false, true, true), "room paused: no capture");
  expect(!ambientCaptureAllowed(true, false, false, false), "no RAM buffers: no capture");

  // The indicator cannot be switched off by server settings.
  expect(ambientBrightness(0, true) == AMBIENT_LED_MIN_BRIGHT, "led_brightness 0 is raised while ambient is on");
  expect(ambientBrightness(10, true) == AMBIENT_LED_MIN_BRIGHT, "low brightness is raised");
  expect(ambientBrightness(200, true) == 200, "higher brightness is kept");
  expect(ambientBrightness(0, false) == 0, "brightness is untouched when ambient is off");
  expect(!ambientMaskApplies(true) && ambientMaskApplies(false), "led_disabled mask ignored only while ambient is on");
  expect(ambientIdleLevel(0.0f) >= 40 && ambientIdleLevel(1.0f) <= 70 && ambientIdleLevel(-5.0f) == ambientIdleLevel(0.0f),
         "breathing level is clamped and clearly visible");
  if (g_fail) { fprintf(stderr, "%d failed\n", g_fail); return 1; }
  printf("ok test_ambient_policy\n");
  return 0;
}
