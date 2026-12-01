// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 The Sarandip Casa authors
// Host test: mic count by build flag (default 1 mic).
//   tools/run_host_tests.sh
#include "mic_config.h"

#include <stdio.h>

static int g_fail = 0;
static void expect(bool cond, const char *msg) {
  if (cond) return;
  fprintf(stderr, "FAIL %s\n", msg);
  g_fail++;
}

static void test_one_mic() {
  for (int req = -1; req <= 3; req++) {
    expect(micModeFor(1, true, req) == 0, "1 mic: mode always 0 (never averaged with zero)");
    expect(micModeFor(1, false, req) == 0, "1 mic, no mic2 hw: mode 0");
  }
  expect(micSlotFor(1, 0) == 0, "1 mic: left slot");
  expect(micSlotFor(1, 1) == 0, "1 mic: server cannot move to the right slot");
  expect(micsInUse(1, true) == 1, "1 mic: mics=1 even if mic2 hw answered");
  expect(micsInUse(1, false) == 1, "1 mic: mics=1");
}

static void test_two_mics_unchanged() {
  // Firmware behaviour (src/main.cpp): mode = mic2Hw ? cfg.micMode : 0; cfg.micMode = constrain(f, 0, 2).
  expect(micModeFor(2, true, 2) == 2, "2 mics: average");
  expect(micModeFor(2, true, 1) == 1, "2 mics: mic2 only");
  expect(micModeFor(2, true, 0) == 0, "2 mics: mic1 only");
  expect(micModeFor(2, true, 9) == 2, "2 mics: clamp high");
  expect(micModeFor(2, true, -3) == 0, "2 mics: clamp low");
  expect(micModeFor(2, false, 2) == 0, "2 mics, no mic2 hw: falls back to mic1");
  expect(micSlotFor(2, 0) == 0 && micSlotFor(2, 1) == 1, "2 mics: slot as configured");
  expect(micsInUse(2, true) == 2, "2 mics: mics=2");
  expect(micsInUse(2, false) == 1, "2 mics, mic2 failed: mics=1 (< mics_expected)");
}

int main() {
  test_one_mic();
  test_two_mics_unchanged();
  expect(MIC_COUNT == 1, "build flag MIC_COUNT=1");
  if (g_fail) {
    fprintf(stderr, "%d failed\n", g_fail);
    return 1;
  }
  printf("ok\n");
  return 0;
}
