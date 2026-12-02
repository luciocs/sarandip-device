// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 The Sarandip Casa authors
#pragma once
// Device profile: pins, wake model defaults and config-key rules. Host-testable (no Arduino).
#include "turn_policy.h"
#include "uplink.h"
#include "wake_model_info.h"

#include <ctype.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Reference board: ESP32-S3 N16R8 (for example YD-ESP32-S3), INMP441 mic, MAX98357A amplifier, WS2812 ring.
static const int BOARD_PIN_BOOT = 0;       // BOOT button: push-to-talk and the setup / factory-reset gestures
static const int BOARD_PIN_RING = 8;
static const int BOARD_PIN_MUTE = 9;       // mute switch: LOW (closed) = muted
static const int BOARD_PIN_MIC_SCK = 5;
static const int BOARD_PIN_MIC_WS = 6;
static const int BOARD_PIN_MIC1_SD = 4;    // INMP441 on I2S0 (L/R to GND = left slot)
static const int BOARD_PIN_MIC2_SD = 7;    // optional second INMP441 on I2S1 (MIC_COUNT=2)
static const int BOARD_PIN_AMP_BCLK = 11;  // MAX98357A
static const int BOARD_PIN_AMP_LRC = 10;
static const int BOARD_PIN_AMP_DIN = 12;
static const int BOARD_PIN_AMP_SD = 13;

// Embedded wake model, selected at build time (custom_wake_model in platformio.ini, see tools/wake_model.py).
// Cutoff and window come from the model manifest; the server may override them in /bloco/config.
static const float DEVICE_WAKE_CUTOFF = WAKE_MODEL_CUTOFF;
static const int DEVICE_WAKE_WINDOW = WAKE_MODEL_WINDOW;
inline const char *wakeModelName() { return WAKE_MODEL_NAME; }

enum { DEVICE_BASE_REJECT = 0, DEVICE_BASE_HTTPS = 1, DEVICE_BASE_HTTP = 2 };

// https:// with a host. http:// only when allowPlainHttp (development builds with -DSARANDIP_ALLOW_HTTP).
inline int classifyDeviceBase(const char *b, bool allowPlainHttp) {
  if (!b) return DEVICE_BASE_REJECT;
  size_t n = strlen(b);
  if (n > 12 && strncmp(b, "https://", 8) == 0) return DEVICE_BASE_HTTPS;
  if (allowPlainHttp && n > 11 && strncmp(b, "http://", 7) == 0) return DEVICE_BASE_HTTP;
  return DEVICE_BASE_REJECT;
}

// Lower-case copy (same as String::toLowerCase) for exact token compares. Does not trim.
inline void copyLower(const char *s, char *dst, int cap) {
  int n = 0;
  if (!s) s = "";
  for (; *s && n < cap - 1; s++) dst[n++] = (char)tolower((unsigned char)*s);
  dst[n] = 0;
}

// 0 off, 2 listen, 1 cancel (any other string, including "false" and "0").
inline int bargeModeFromToken(const char *s) {
  char b[16];
  copyLower(s, b, (int)sizeof b);
  if (strcmp(b, "off") == 0) return 0;
  if (strcmp(b, "listen") == 0) return 2;
  return 1;
}

// Only the string "off" turns it off; "false" keeps it on.
inline bool ambientFromListenToken(const char *s) {
  char b[16];
  copyLower(s, b, (int)sizeof b);
  return strcmp(b, "off") != 0;
}

// Ambient listening is OFF by default and opt-in twice:
//   1. the build must allow it (-DSARANDIP_AMBIENT_ALLOWED=1, see env sarandip-s3-ambient in platformio.ini).
//      A stock build is "locked off": no server key can turn it on, exactly like the first public release.
//   2. the server must switch it on for THIS device with ambient_listen "on" (or ambient_enabled 1) in
//      GET /bloco/config. Any other value, a missing key in a full config, or an unreachable server leaves it off.
// While it is on the LED ring shows it (see ambient_indicator.h), the mute switch and a server-side room pause
// stop capture, and audio only ever lives in RAM. Capture after the wake word, the button or the touch pad is unchanged.
#ifndef SARANDIP_AMBIENT_ALLOWED
#define SARANDIP_AMBIENT_ALLOWED 0
#endif
static const bool PROFILE_AMBIENT_LOCKED_OFF = !SARANDIP_AMBIENT_ALLOWED;
constexpr bool ambientDefaultOn() { return false; }   // never on at boot: the server must opt this device in

// Only the exact token "on" opts in (unlike ambientFromListenToken, where anything but "off" counts as on).
inline bool ambientOptInToken(const char *s) {
  char b[16];
  copyLower(s, b, (int)sizeof b);
  return strcmp(b, "on") == 0;
}

// keyIsString false = the JSON value was not a string (boolean, number, missing key).
inline int bargeModeAfterConfig(int current, bool keyIsString, const char *token) {
  if (!keyIsString) return current;
  return bargeModeFromToken(token);
}

// listenIsString wins over ambient_enabled. Both missing keep current.
inline bool ambientAfterConfig(bool current, bool listenIsString, const char *listen,
                               bool enabledIsNumber, int enabled) {
  if (listenIsString) return ambientFromListenToken(listen);
  if (enabledIsNumber) return enabled != 0;
  return current;
}

// Opt-in decision for a server config. Locked builds always return false. Otherwise: listen token "on" or
// ambient_enabled == 1 opts in; any other value opts out; both keys missing keep `current`.
inline bool ambientAfterConfigProfile(bool current, bool listenIsString, const char *listen,
                                      bool enabledIsNumber, int enabled) {
  if (PROFILE_AMBIENT_LOCKED_OFF) return false;
  if (listenIsString) return ambientOptInToken(listen);
  if (enabledIsNumber) return enabled == 1;
  return current;
}

struct ListenPolicy {
  bool ambientOn;
  int bargeMode;
  bool followUp;
  bool wsEnabled;
  int turnUplink;
};

// What the device does when GET /bloco/config did not apply (network, md5, base).
inline ListenPolicy listenPolicyUnconfigured() {
  ListenPolicy p;
  p.ambientOn = ambientDefaultOn();
  p.bargeMode = 1;
  p.followUp = FOLLOW_UP_EMBEDDED_DEFAULT;
  p.wsEnabled = false;
  p.turnUplink = TURN_UPLINK_HTTP;
  return p;
}

inline bool listenPolicyNominal(const ListenPolicy &p) {
  return !p.ambientOn && p.bargeMode == 0 && !p.followUp && !p.wsEnabled &&
         p.turnUplink == TURN_UPLINK_HTTP;
}

// Applies only the keys a server needs to send for nominal use. Never turns ambient or barge-in on.
inline ListenPolicy listenPolicyFromConfig(bool ambientListenOff, bool bargeOff, bool followOff) {
  ListenPolicy p = listenPolicyUnconfigured();
  if (ambientListenOff) p.ambientOn = ambientFromListenToken("off");
  if (bargeOff) p.bargeMode = bargeModeFromToken("off");
  if (followOff) parseFollowUp("off", p.followUp);
  p.wsEnabled = false;
  p.turnUplink = TURN_UPLINK_HTTP;
  return p;
}

inline bool httpTurnPlaysAudio(int code, bool audioContentType, bool ledMuted) {
  return code == 200 && audioContentType && !ledMuted;
}

inline bool httpTurnSilent(int code) { return code == 204; }

// 400 = invalid body or missing wake clip. 401 = auth. Neither plays audio.
inline bool httpTurnRejected(int code) { return code == 400 || code == 401; }

// wake_clip != 0 enables the optional training upload. It does not affect the multipart turn decision.
inline bool wakeClipTrains(int wakeClip) { return wakeClip != 0; }

inline bool wakeGateNeedsMultipart(bool wakeTurn, size_t wakeSamples) {
  (void)wakeTurn;
  return wakeSamples > 0;
}

enum { WAKE_UPLOAD_NONE = 0, WAKE_UPLOAD_LEGACY_WAV = 1, WAKE_UPLOAD_MULTIPART = 2 };

// A wake turn is uploaded as multipart with the wake clip. Without a server or without samples nothing is sent.
inline int wakeUploadKind(bool sarandipActive, size_t wakeSamples) {
  if (!sarandipActive || wakeSamples == 0) return WAKE_UPLOAD_NONE;
  return WAKE_UPLOAD_MULTIPART;
}

// Model file id: [A-Za-z0-9_-]{1,64}. Display labels with spaces or commas are rejected.
inline bool modelIdOk(const char *name) {
  if (!name || !name[0]) return false;
  if (strlen(name) > 64) return false;
  for (const char *p = name; *p; p++) {
    unsigned char c = (unsigned char)*p;
    if (!(isalnum(c) || c == '_' || c == '-')) return false;
  }
  return true;
}

inline bool md5HexOk(const char *s) {
  if (!s || strlen(s) != 32) return false;
  for (int i = 0; i < 32; i++) if (!isxdigit((unsigned char)s[i])) return false;
  return true;
}

// Accepted size window for a downloaded model (same as httpsGetBin).
static const int MODEL_BIN_MIN = 1000;
static const int MODEL_BIN_MAX = 400000;

inline bool modelBytesInRange(int n) { return n >= MODEL_BIN_MIN && n <= MODEL_BIN_MAX; }

// base is the config origin (it may carry a path prefix). A path /models/x.tflite is joined to the host,
// not to the prefix: https://example.com/models/x.tflite. An absolute URL is used as is.
inline bool resolvePublishedModelUrl(const char *base, const char *modelUrl, char *dst, int cap) {
  if (!dst || cap < 12 || !modelUrl || !modelUrl[0]) return false;
  if (!strncmp(modelUrl, "https://", 8) || !strncmp(modelUrl, "http://", 7)) {
    if ((int)strlen(modelUrl) >= cap) return false;
    memcpy(dst, modelUrl, strlen(modelUrl) + 1);
    return true;
  }
  if (modelUrl[0] != '/' || !base) return false;
  int skip = 0;
  if (!strncmp(base, "https://", 8)) skip = 8;
  else if (!strncmp(base, "http://", 7)) skip = 7;
  else return false;
  const char *host = base + skip;
  const char *slash = strchr(host, '/');
  int origin = slash ? (int)(slash - base) : (int)strlen(base);
  if (origin < skip + 1) return false;
  int n = origin + (int)strlen(modelUrl);
  if (n >= cap) return false;
  memcpy(dst, base, (size_t)origin);
  memcpy(dst + origin, modelUrl, strlen(modelUrl) + 1);
  return true;
}

// A verified (md5) download keeps its published name. Otherwise the embedded model is used.
inline const char *modelNameFor(const char *wakeWord, const char *model, bool verifiedDownload) {
  if (verifiedDownload && modelIdOk(model)) return model;
  if (wakeWord && strcmp(wakeWord, wakeModelName()) == 0) return wakeModelName();
  if (model && strcmp(model, wakeModelName()) == 0) return wakeModelName();
  return wakeModelName();
}

inline bool displayIsModelId(const char *display) {
  return display && strcmp(display, wakeModelName()) == 0;
}

// follow_up "on"|"off" wins; otherwise numeric/boolean follow_up_enabled (false = 0).
inline bool followFromConfig(bool current, bool hasString, const char *str, bool hasEnabled, int enabled) {
  if (hasString) {
    bool on = current;
    if (!parseFollowUp(str, on)) return current;
    return on;
  }
  if (hasEnabled) return enabled != 0;
  return current;
}

// The firmware jNum treats a false prefix as 0 and true as 1.
inline bool wsFromConfig(bool current, bool present, int value) {
  if (!present) return current;
  return value != 0;
}

// wake_min_hi wins; min_hi only when the long key is absent (older configs).
inline bool takeWakeMinHi(bool hasWake, int wake, bool hasShort, int shortHi, int &out) {
  if (hasWake) { out = wake; return true; }
  if (hasShort) { out = shortHi; return true; }
  return false;
}

// mic_gain wins; "gain" only when mic_gain is absent.
inline bool takeMicGain(bool hasMic, float mic, bool hasGain, float gain, float &out) {
  if (hasMic) { out = mic; return true; }
  if (hasGain) { out = gain; return true; }
  return false;
}
