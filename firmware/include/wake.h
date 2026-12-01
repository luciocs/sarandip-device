// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 The Sarandip Casa authors
// On-device wake words (microWakeWord v2 streaming TFLite Micro models, ESPHome feature pipeline).
// v0.3: up to WAKE_MAX models run in parallel on the SAME feature stream (features computed once).
#pragma once
#include <Arduino.h>
#define WAKE_MAX 4
struct WakeEvent { bool detected; uint8_t avg, max; int8_t idx; uint16_t hi; uint8_t cut; };   // idx = which model fired (-1 none); hi/cut = frames >= cutoff and cutoff used (0-255)
bool wakeBegin(int idx, const uint8_t *model, size_t arenaHint, float cutoff, int window);  // (re)load slot idx
void wakeUnload(int idx);
void wakeSetCutoff(int idx, float cutoff, int window);
void wakeReset();                       // clear all histories + 1 s cool-off
WakeEvent wakeFeed(const int16_t *s, size_t n);  // 16 kHz mono PCM16
bool wakeReady();                       // at least one slot loaded
bool wakeSlotReady(int idx);
int wakeCount();
size_t wakeArenaSize();                 // sum over slots
uint8_t wakePeak();
// v0.4.2 wake calibration stats (no audio): one "episode" per burst of model activity (raw prob >= 0.40 until ~0.9 s
// below 0.20). Detected episodes and near misses (max raw prob >= 0.50, no detection) go to a 32-entry RAM ring with the
// max sliding-window averages for windows 10/12/16/20 and the configured one, so cutoff/window can be tuned offline.
struct WakeEp { uint32_t seq, ms; int8_t idx; bool det; uint8_t maxP, a10, a12, a16, a20, aW, win, cut; uint16_t hi, len; uint8_t pb, blk; };  // blk: 1 = blocked by wake_min_hi  // pb: 1 = during playback (barge-in)
uint32_t wakeEpSeq();                                   // last episode seq (0 = none since boot)
bool wakeEpGet(uint32_t seq, WakeEp &out);              // false if not (or no longer) in the ring
void wakeSlotStats(int idx, uint32_t &det, uint32_t &nearN, uint8_t &win, uint8_t &cut);
// v0.4.4 barge-in / false-positive guards (runtime, no reflash):
void wakeSetBoost(float add);   // added to every cutoff (0 = normal; >0 while the device is speaking) and marks episodes pb=1
void wakeSetMinHiSlot(int i, int n);   // v0.4.11: per-model gate (-1 = use global wake_min_hi)
int wakeMinHiOf(int i);
void wakeSetMinHi(int n);       // extra detection gate: >= n frames at/above the cutoff in the episode (0 = off)
void wakeSetPlayback(bool on);  // v0.4.5: episodes marked pb=1; wake_min_hi not applied while the device speaks (barge-in)
uint32_t wakeBlockedHi();        // v0.4.5: episodes blocked by wake_min_hi since boot
void wakeCountStart(uint8_t thrU8);   // v0.4.7: count inferences >= thr (max over models) from now (0 = stop)
uint16_t wakeCountGet();
uint32_t wakeInferSeq();             // v0.4.7: inference frames seen (all models share frames)
uint32_t wakePbSeq();                // v0.4.7: frames seen while the device speaks (trace index)
int wakeTrace(uint8_t *out, int n);  // v0.4.7: last n per-frame max scores (0-255) while the device speaks; returns count
uint8_t wakeShortAvg(int n);     // v0.4.6: max short average (0-255) over models, for the barge-in duck trigger
