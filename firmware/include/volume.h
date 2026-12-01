// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 The Sarandip Casa authors
#pragma once
// 0.7.6 speaker volume. Host-tested (test/test_volume.cpp). No Arduino.
//
// GET /bloco/config is an integer 0–100. The WebSocket config is a fraction
// 0–1 (0.8 == 80). 80 is unity. From 80 to 100 the scale rises to 1.80x so
// a noisy room is louder than a +25% cap. The product spk_gain *
// scale never exceeds 1.0.
//
// The last clamped value is what NVS keeps (sc_srd/vol). Missing or
// out-of-range storage loads 80. effSpeakerGain still returns the local gain
// until srdActive && srd.have, same gate as 0.7.5.

#include <math.h>

static const int VOLUME_MIN = 0;
static const int VOLUME_MAX = 100;
static const int VOLUME_UNITY = 80;
static const int VOLUME_DEFAULT = 80;

constexpr float VOLUME_SCALE_AT_MAX = 1.80f;
constexpr float SPK_GAIN_ABS_MAX = 1.0f;

struct VolumeSlot {
  int value;
  bool present;
};

inline int clampVolume(int v) {
  if (v < VOLUME_MIN) return VOLUME_MIN;
  if (v > VOLUME_MAX) return VOLUME_MAX;
  return v;
}

// HTTP truncates (0.7.0). The socket rounds. A 1 on the HTTP scale stays 1.
inline int volumeFromChannel(float raw, bool fromWs) {
  int v = fromWs ? (int)lrintf(raw * 100.0f) : (int)raw;
  return clampVolume(v);
}

inline float volumeScale(int volume) {
  int v = clampVolume(volume);
  if (v <= VOLUME_UNITY) return (float)v / (float)VOLUME_UNITY;
  float t = (float)(v - VOLUME_UNITY) / (float)(VOLUME_MAX - VOLUME_UNITY);
  float s = 1.0f + t * (VOLUME_SCALE_AT_MAX - 1.0f);
  if (s < 0.0f) s = 0.0f;
  if (s > VOLUME_SCALE_AT_MAX) s = VOLUME_SCALE_AT_MAX;
  return s;
}

inline float speakerGain(float spkGain, int volume) {
  if (spkGain < 0.0f) spkGain = 0.0f;
  float g = spkGain * volumeScale(volume);
  if (g < 0.0f) g = 0.0f;
  if (g > SPK_GAIN_ABS_MAX) g = SPK_GAIN_ABS_MAX;
  return g;
}

// Same gate as 0.7.5 effSpkGain. Persisted volume sits in srd.volume and
// only reaches the speaker after a server config has been applied.
inline float effSpeakerGain(float spkGain, int volume, bool srdActive, bool have) {
  if (!srdActive || !have) return spkGain;
  return speakerGain(spkGain, volume);
}

inline VolumeSlot volumeRemember(int volume) { return VolumeSlot{clampVolume(volume), true}; }

inline int volumeRecall(const VolumeSlot &slot) {
  if (!slot.present) return VOLUME_DEFAULT;
  if (slot.value < VOLUME_MIN || slot.value > VOLUME_MAX) return VOLUME_DEFAULT;
  return slot.value;
}
