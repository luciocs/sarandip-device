// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 The Sarandip Casa authors
#pragma once
// LED ring palettes. The Color() helpers live in ledTask (they need the NeoPixel
// instance). This header only names the selected palette for logs and docs.
//
// Default (no flag, or -DRING_PALETTE_BLUE): Friday 0.7.7-friday tones, uniform
// fill on every LED. No green. Main blue ~#0A3CFF, light cyan listening, indigo
// thinking, cool white boot/ambient. Red stays mute / error / room-paused.
// Orange is only "server unreachable".
//
// Optional build flags (mutually exclusive; first match wins in this order):
//   -DRING_PALETTE_LEGACY  previous Casa look (blue comet listening, green speaking)
//   -DRING_PALETTE_YELLOW  yellow-accent variant (warm gold listening/speaking,
//                          orange thinking; red still mute/error/pause)
//
// Public firmware defaults to blue so a stock 8-LED ring matches the Friday
// reference device, without a green speaking fill.

#if defined(RING_PALETTE_LEGACY)
#define RING_PALETTE_NAME "legacy"
#elif defined(RING_PALETTE_YELLOW)
#define RING_PALETTE_NAME "yellow"
#else
#define RING_PALETTE_NAME "blue"
#endif
