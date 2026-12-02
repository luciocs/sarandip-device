// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 The Sarandip Casa authors
#pragma once
// Ambient listening policy and the always-visible indicator. Host-testable (no Arduino).
//
// Rules (tested in test/test_ambient_policy.cpp):
//   - capture needs: server opt-in AND not muted AND not room-paused AND RAM buffers;
//   - while ambient is enabled (and not muted or paused) the ring is ALWAYS lit: server settings for LED
//     brightness, disabled LEDs or "idle ring off" cannot hide it;
//   - muted and paused have their own red patterns and always win.
#include <stdint.h>

static const uint8_t AMBIENT_LED_MIN_BRIGHT = 128;   // floor for the global brightness while ambient is on
static const uint8_t AMBIENT_LED_BASE = 40;          // breathing level 40..70 of 255 (was 10..24: too faint)
static const uint8_t AMBIENT_LED_SWING = 30;

// May the microphones feed the ambient segmenter right now?
constexpr bool ambientCaptureAllowed(bool serverOptIn, bool muted, bool roomPaused, bool buffersOk) {
  return serverOptIn && !muted && !roomPaused && buffersOk;
}

// Breathing level for x in 0..1 while idle.
inline uint8_t ambientIdleLevel(float x) {
  if (x < 0.0f) x = 0.0f;
  if (x > 1.0f) x = 1.0f;
  return (uint8_t)(AMBIENT_LED_BASE + x * AMBIENT_LED_SWING);
}

// Global brightness the LED task must apply. cfgBright is the server's led_brightness (0..255).
constexpr uint8_t ambientBrightness(uint8_t cfgBright, bool indicatorOn) {
  return (indicatorOn && cfgBright < AMBIENT_LED_MIN_BRIGHT) ? AMBIENT_LED_MIN_BRIGHT : cfgBright;
}

// May the server's led_disabled mask black out this pixel?
constexpr bool ambientMaskApplies(bool indicatorOn) { return !indicatorOn; }
