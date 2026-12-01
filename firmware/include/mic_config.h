// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 The Sarandip Casa authors
#pragma once
// Number of microphones on the board, by build flag. Host-testable (test/test_mic_config.cpp).
//   MIC_COUNT=1 (default)  one INMP441 on GPIO4, L/R to GND = left slot. The empty channel is never read or averaged.
//   MIC_COUNT=2            INMP441 master on I2S0 (GPIO4) + slave on I2S1 (GPIO7).
// No server key (mic_mode, mic1_slot) can turn on a second mic in a 1-mic build.
#ifndef MIC_COUNT
#define MIC_COUNT 1
#endif
static_assert(MIC_COUNT == 1 || MIC_COUNT == 2, "MIC_COUNT must be 1 or 2");

// Effective mic_mode: 0 = mic 1 only, 1 = mic 2 only, 2 = average. Without a 2nd mic (build or hardware) always 0.
inline int micModeFor(int micCount, bool mic2Hw, int requested) {
  if (micCount < 2 || !mic2Hw) return 0;
  return requested < 0 ? 0 : (requested > 2 ? 2 : requested);
}

// Mic 1 slot: 0 = left (L/R to GND), 1 = right. With 1 mic it is always left.
inline int micSlotFor(int micCount, int requestedSlot) {
  if (micCount < 2) return 0;
  return requestedSlot ? 1 : 0;
}

// How many mics are in use (status "mics"). Compare with "mics_expected" to detect a missing one.
inline int micsInUse(int micCount, bool mic2Hw) { return (micCount >= 2 && mic2Hw) ? 2 : 1; }
