// SPDX-License-Identifier: Apache-2.0
// Optional 1.28" round GC9A01 display (build flag -DSARANDIP_DISPLAY). Without the flag every call below is an
// empty inline function and nothing from the display module is linked, so the audio firmware is byte-for-byte what it was.
// Wiring and pins: docs/display-gc9a01.md.
#pragma once
#include <stdint.h>

#ifdef SARANDIP_DISPLAY
void displayBegin(int pinMuteSwitch);   // once, from setup(): starts a low-priority task on core 0 that owns the SPI bus
// Mirrors the LED state. state = the firmware State enum (BOOT..ERROR). Cheap and lock-free: call it as often as you like.
void displayPost(uint8_t state, bool paused, bool amb, bool ambSpeech, bool noServer);
void displayVolume(int vol);            // 0..100: brief volume arc overlay (touch slider), ~1.4 s
void displaySmile(uint16_t ms, bool sticky);   // speaking face smiles for ms once it is speaking (emotion tag). sticky = survives an idle state until used (serial test), max 120 s
void displayMicLevel(uint8_t lvl, uint8_t rem); // listening: mic level above the floor 0..255 and time left before the no-speech timeout 255..0 (255 = speech started)
void displaySpkLevel(uint8_t v);        // playback level 0..255 (RMS of the reply PCM before the volume gain), from writeSpk; only the speaking face styles 1..3 use it
void displayDemoNext();                 // serial 'd': steps through every face for bench tests; after the last one it goes back to live
#else
inline void displayBegin(int) {}
inline void displayPost(uint8_t, bool, bool, bool, bool) {}
inline void displayVolume(int) {}
inline void displaySmile(uint16_t, bool) {}
inline void displayMicLevel(uint8_t, uint8_t) {}
inline void displaySpkLevel(uint8_t) {}
inline void displayDemoNext() {}
#endif
