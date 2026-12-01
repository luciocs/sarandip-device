// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 The Sarandip Casa authors
#pragma once
// Pure decisions for the earcon and the follow-up (continuation) listening window.
// No Arduino, so the host tests can lock the contract.
//
// Contract with the server (GET /bloco/config and POST /bloco/turn):
//   earcon: "on" | "off" | "after_accept" | "phrase". Absent = keep the current value.
//     on           = beep before recording and when recording closes, before the POST.
//     off          = no beep.
//     after_accept = beep only after a 200 with audio, right before playing. A 204 plays nothing.
//     phrase       = no beep (same as off on the device). The server opens the answer with a
//                    short spoken line. Embedded default.
//   follow_up: "on" | "off". Absent = keep the current value.
//     With follow_up off the device does not wait, does not record again and sends no header.
//   Response: X-Sarandip-Follow-Up: <ms>  (only when follow_up is on, the audio played to the
//     end and <ms> > 0). The window is clamped to 4000..6000 ms.
//   After the answer: wait FOLLOW_ECHO_MS (echo, mic off) and record with the VAD until the
//     window ends. Speech -> POST /bloco/turn without the wake part, with
//     X-Sarandip-Follow-Up: 1. Silence -> back to the wake word. This is not barge-in.
//
// Embedded defaults: follow_up on, earcon phrase, vad_end_silence_ms 1200, vad_min_speech_ms 300.

#include <ctype.h>
#include <math.h>
#include <stdint.h>

enum EarconMode {
  EARCON_ON = 0,
  EARCON_OFF = 1,
  EARCON_AFTER_ACCEPT = 2,
  EARCON_PHRASE = 3
};

static const int EARCON_EMBEDDED_DEFAULT = EARCON_PHRASE;
static const bool FOLLOW_UP_EMBEDDED_DEFAULT = true;

// 0.5.0–0.6.0: end silence by how much speech had already accumulated.
static const int VAD_END_SILENCE_OLD_SHORT = 550;   // speech < 1.5 s
static const int VAD_END_SILENCE_OLD_MID = 900;     // speech <= 4 s
static const int VAD_END_SILENCE_OLD_LONG = 1300;   // speech > 4 s
// 0.6.1: one value for the question and the follow-up window.
// 0.7.2: the question cap is 15 s (was 8 s). Ambient stays 8 s and must not pull the question down.
static const int VAD_END_SILENCE_MS_DEFAULT = 1200;
static const int VAD_END_SILENCE_MIN = 200;
static const int VAD_END_SILENCE_MAX = 3000;
static const int VAD_MIN_SPEECH_MS_DEFAULT = 300;   // unchanged; now also accepted as vad_min_speech_ms
static const int VAD_MIN_SPEECH_MIN = 100;
static const int VAD_MIN_SPEECH_MAX = 2000;
// Peak-gate ceiling as a fraction of the speech peak. 0.50 = -6 dB (0.5.3–0.6.0); 0.25 = -12 dB (0.6.1).
constexpr float VAD_PEAK_GATE_OLD = 0.50f;
constexpr float VAD_PEAK_GATE = 0.25f;

static const uint32_t FOLLOW_MIN_MS = 4000;
static const uint32_t FOLLOW_MAX_MS = 6000;
static const uint32_t FOLLOW_ECHO_MS = 300;
static const int FOLLOW_MAX_HOPS = 4;

// Question safety cap. 0.5.0–0.7.1 stopped at 8 s even when the server already accepted 15 s,
// because max_utterance_ms (ambient contract, <= 8 s) was also applied to record().
static const int TURN_MAX_MS_OLD = 8000;
static const int TURN_MAX_MS = 15000;
static const int AMBIENT_MAX_MS = 8000;

// Compared in lower case, as readHead leaves the header name.
static const char FOLLOW_HEADER_PREFIX[] = "x-sarandip-follow-up:";
// Header of the continuation POST (no wake clip).
static const char FOLLOW_REQ_HEADER[] = "X-Sarandip-Follow-Up: 1\r\n";

static_assert(EARCON_EMBEDDED_DEFAULT == EARCON_PHRASE, "0.6.1 earcon default");
static_assert(FOLLOW_UP_EMBEDDED_DEFAULT == true, "follow_up default");
static_assert(VAD_END_SILENCE_MS_DEFAULT == 1200, "end silence");
static_assert(VAD_END_SILENCE_MS_DEFAULT > VAD_END_SILENCE_OLD_SHORT, "longer than the 550 ms tier");
static_assert(VAD_MIN_SPEECH_MS_DEFAULT == 300, "min speech unchanged");
static_assert(VAD_PEAK_GATE < VAD_PEAK_GATE_OLD, "looser peak gate");
static_assert(FOLLOW_MIN_MS == 4000 && FOLLOW_MAX_MS == 6000, "follow window 4-6 s");
static_assert(FOLLOW_ECHO_MS == 300, "echo wait");
static_assert(FOLLOW_MIN_MS <= FOLLOW_MAX_MS, "follow range");
static_assert(5000u >= FOLLOW_MIN_MS && 5000u <= FOLLOW_MAX_MS, "server 5000 ms window passes through");
static_assert(TURN_MAX_MS == 15000 && TURN_MAX_MS > TURN_MAX_MS_OLD, "question cap 15 s");
static_assert(AMBIENT_MAX_MS == TURN_MAX_MS_OLD, "ambient stays 8 s");

inline const char *earconName(int mode) {
  if (mode == EARCON_OFF) return "off";
  if (mode == EARCON_AFTER_ACCEPT) return "after_accept";
  if (mode == EARCON_PHRASE) return "phrase";
  return "on";
}

// 0.5.7 schedule: both cues happen before the server decides.
inline bool earconBeforeRecord(int mode) { return mode == EARCON_ON; }
inline bool earconAfterRecord(int mode) { return mode == EARCON_ON; }
inline bool earconOnAccept(int mode) { return mode == EARCON_AFTER_ACCEPT; }

inline bool eqTok(const char *s, const char *lit) {
  if (!s) return false;
  while (*s == ' ' || *s == '\t') s++;
  while (*lit) {
    if (!*s || tolower((unsigned char)*s) != (unsigned char)*lit) return false;
    s++;
    lit++;
  }
  while (*s == ' ' || *s == '\t') s++;
  return *s == '\0';
}

// false = unknown token: the caller keeps the previous value.
inline bool parseEarconMode(const char *s, int &mode) {
  if (eqTok(s, "on")) { mode = EARCON_ON; return true; }
  if (eqTok(s, "off")) { mode = EARCON_OFF; return true; }
  if (eqTok(s, "after_accept")) { mode = EARCON_AFTER_ACCEPT; return true; }
  if (eqTok(s, "phrase")) { mode = EARCON_PHRASE; return true; }
  return false;
}

// What record() used through 0.6.0. A pause longer than this ended the capture.
inline int legacyAdaptiveEndMs(uint32_t speechMs) {
  if (speechMs < 1500u) return VAD_END_SILENCE_OLD_SHORT;
  if (speechMs <= 4000u) return VAD_END_SILENCE_OLD_MID;
  return VAD_END_SILENCE_OLD_LONG;
}

// True when a quiet stretch of pauseMs ends the turn. The clock starts on the first quiet frame (no extra hangover).
inline bool pauseEndsTurn(int endSilenceMs, int pauseMs) {
  return pauseMs > endSilenceMs;
}

inline int clampVadMs(int ms, int lo, int hi) {
  if (ms < lo) return lo;
  if (ms > hi) return hi;
  return ms;
}

inline bool parseFollowUp(const char *s, bool &on) {
  if (eqTok(s, "on")) { on = true; return true; }
  if (eqTok(s, "off")) { on = false; return true; }
  return false;
}

// Value after the colon. 0 = absent, zero or garbage. Not clamped here;
// followUpWindowMs clamps to 4-6 s.
inline uint32_t parseFollowHeaderMs(const char *value) {
  if (!value) return 0;
  while (*value == ' ' || *value == '\t') value++;
  if (*value < '1' || *value > '9') return 0;
  uint32_t v = 0;
  for (; *value >= '0' && *value <= '9'; value++) {
    uint32_t d = (uint32_t)(*value - '0');
    if (v > (4294967295u - d) / 10u) return FOLLOW_MAX_MS;
    v = v * 10u + d;
  }
  return v;
}

inline uint32_t clampFollowMs(uint32_t headerMs) {
  if (headerMs == 0) return 0;
  if (headerMs < FOLLOW_MIN_MS) return FOLLOW_MIN_MS;
  if (headerMs > FOLLOW_MAX_MS) return FOLLOW_MAX_MS;
  return headerMs;
}

// 0 = do not open a window (no wait, no second POST). followEnabled false => always 0.
// playedToEnd: a 200 with audio that played to the end (not stopped by button, mute or barge-in).
inline uint32_t followUpWindowMs(bool followEnabled, bool playedToEnd, uint32_t headerMs) {
  if (!followEnabled || !playedToEnd) return 0;
  return clampFollowMs(headerMs);
}

// Recording limits. Negative = use the cfg of a normal turn.
// liveFloor: the continuation does not use the ring frozen before the answer (the mics
// were off during TTS). The same energy VAD lowers the floor from what the mic hears now.
// It is not a new detector.
struct RecLimit {
  int maxMs;
  int noSpeechMs;
  int ignoreMs;
  bool liveFloor;
};

inline RecLimit defaultRecLimit() {
  RecLimit r;
  r.maxMs = -1;
  r.noSpeechMs = -1;
  r.ignoreMs = -1;
  r.liveFloor = false;
  return r;
}

// Continuation window: the cap and the "no speech" limit are the window itself; ignore is 0
// because the echo wait already happened before the mic opened.
inline RecLimit followUpRecLimit(uint32_t windowMs) {
  RecLimit r;
  r.maxMs = (int)windowMs;
  r.noSpeechMs = (int)windowMs;
  r.ignoreMs = 0;
  r.liveFloor = true;
  return r;
}

// Continuation is marked on both channels (WS and HTTP). 0 on a normal turn.
inline int followUpJsonFlag(bool follow) { return follow ? 1 : 0; }
// POST header. nullptr on a normal turn (the line is not sent).
inline const char *followUpHttpExtra(bool follow) { return follow ? FOLLOW_REQ_HEADER : nullptr; }

// The continuation mic opens only after the answer stopped playing.
// ttsStillArriving: tts_start without tts_end. 0 = cannot open yet.
// The instant is the later of playback end and tts_end, plus the echo wait.
inline uint32_t followMicOpenAt(uint32_t playEndedAt, uint32_t ttsEndedAt, bool ttsStillArriving) {
  if (ttsStillArriving || playEndedAt == 0) return 0;
  uint32_t end = playEndedAt;
  if (ttsEndedAt > end) end = ttsEndedAt;
  return end + FOLLOW_ECHO_MS;
}

// Window [openAt, openAt + windowMs). windowMs is the server value (for example 5000).
inline bool followWindowOpen(uint32_t now, uint32_t openAt, uint32_t windowMs) {
  if (!openAt || !windowMs || now < openAt) return false;
  return (now - openAt) < windowMs;
}

inline uint32_t followWindowLeftMs(uint32_t now, uint32_t openAt, uint32_t windowMs) {
  if (!followWindowOpen(now, openAt, windowMs)) return 0;
  return windowMs - (now - openAt);
}

// VAD threshold: a multiple of the noise floor, never below the absolute minimum.
inline float vadOnThreshold(float noiseFloor, float mult, float minAbs) {
  float t = noiseFloor * mult;
  return t > minAbs ? t : minAbs;
}

inline bool rmsAboveNoise(float rms, float noiseFloor, float mult, float minAbs) {
  return rms > vadOnThreshold(noiseFloor, mult, minAbs);
}

// The floor only goes down with a quieter frame; a speech frame never raises it.
// A dead (near-zero) frame does not count: a glitch would drop the threshold and room noise would become "speech".
inline float pullNoiseDown(float noise, float rms, float cap) {
  if (cap > 0.f && noise > cap) noise = cap;
  if (rms < 1.f) return noise;
  if (rms >= noise) return noise;
  if (rms < noise * 0.25f) return noise;
  float n = 0.5f * noise + 0.5f * rms;
  if (cap > 0.f && n > cap) n = cap;
  if (n < 1.f) n = 1.f;
  return n;
}

// Question cap. bufferMaxMs is what the record buffer can hold (15 s with PSRAM, 5 s without).
// srv ambient max_utterance_ms is NOT an input: that key stays on the 8 s ambient contract.
inline int turnRecMaxMs(int cfgMax, int bufferMaxMs) {
  int m = cfgMax > 0 ? cfgMax : TURN_MAX_MS;
  if (m > TURN_MAX_MS) m = TURN_MAX_MS;
  if (bufferMaxMs > 0 && m > bufferMaxMs) m = bufferMaxMs;
  if (m < 1000) m = 1000;
  return m;
}

inline int ambientRecMaxMs(int srvMaxUtt) {
  int m = srvMaxUtt > 0 ? srvMaxUtt : AMBIENT_MAX_MS;
  if (m > AMBIENT_MAX_MS) m = AMBIENT_MAX_MS;
  if (m < 1000) m = 1000;
  return m;
}

// After speech has started, a pre-wake floor that was too low keeps office noise above vad_off
// and the question runs to the cap (field: audio_ms=8000, endpoint=device, 03/11). Quiet frames
// (below half the speech peak) pull the floor UP, but never high enough that vad_off swallows
// speech within 12 dB of the peak. pullNoiseDown still owns the downward direction.
inline float raiseFloorDuringSpeech(float noise, float rms, float speechPk, float floorCap) {
  if (!(speechPk > 0.f) || rms < 1.f || rms >= speechPk * 0.5f) return noise;
  float n = 0.85f * noise + 0.15f * rms;
  float cap = speechPk * 0.35f;
  if (floorCap > 0.f && cap > floorCap) cap = floorCap;
  if (n > cap) n = cap;
  if (n < 1.f) n = 1.f;
  if (n < noise) return noise;
  return n;
}

// One 20 ms frame after the ignore window. SIL when silence has passed endSilenceMs.
// The sample cap (max) stays in record(); this only decides voice vs silence.
enum { VAD_TICK_CONT = 0, VAD_TICK_SIL = 1 };

struct VadTick {
  float noise;
  float speechPk;
  float gate;
  float thr;
  bool spoke;
  bool inSeg;
  bool voiced;
  bool confirmed;
  bool started;
  uint32_t lastVoice;
  uint32_t speechMs;
  uint8_t hist;
};

inline int vadPopcount(uint8_t h) {
  int b = 0;
  while (h) { b += h & 1; h = (uint8_t)(h >> 1); }
  return b;
}

inline int vadTick(VadTick &s, float rms, uint32_t nowMs, bool live, bool floorFreeze,
                   float onK, float offK, float minAbs, float floorCap,
                   int endSilenceMs, int minSpeechMs, int confirmN, int confirmWin) {
  s.started = false;
  s.voiced = false;
  s.confirmed = false;
  if (rms > s.speechPk) s.speechPk = rms;
  else if (s.speechPk > 0.f && rms > s.speechPk * 0.5f)
    s.speechPk = 0.997f * s.speechPk + 0.003f * rms;
  if (s.spoke) {
    float raised = raiseFloorDuringSpeech(s.noise, rms, s.speechPk, floorCap);
    if (raised > s.noise) s.noise = raised;
  }
  float onThr = s.noise * onK; if (onThr < minAbs) onThr = minAbs;
  float offThr = s.noise * offK; if (offThr < minAbs) offThr = minAbs;
  s.thr = onThr;
  bool voice = rms > (s.inSeg ? offThr : onThr);
  s.inSeg = voice;
  bool gateOn = s.speechPk > s.noise * 3.f || (s.spoke && s.speechPk > onThr);
  if (gateOn && s.speechPk > 0.f) {
    s.gate = sqrtf(s.noise * s.speechPk);
    float capG = s.speechPk * VAD_PEAK_GATE;
    if (s.gate > capG) s.gate = capG;
    if (rms < s.gate) { voice = false; s.inSeg = false; }
  }
  // Follow-up starts with the floor cap still high. Speech well above min_abs counts
  // before that cap has fallen, or the 5 s window ends with nothing sent.
  if (live && !s.spoke && minAbs > 0.f && rms > minAbs * 8.f) { voice = true; s.inSeg = true; }
  int win = confirmWin < 1 ? 1 : (confirmWin > 8 ? 8 : confirmWin);
  int need = confirmN < 1 ? 1 : confirmN;
  if (need > win) need = win;
  uint8_t wmask = (uint8_t)((1u << win) - 1);
  s.hist = (uint8_t)(((s.hist << 1) | (voice ? 1 : 0)) & wmask);
  bool conf = vadPopcount(s.hist) >= need;
  s.voiced = voice;
  s.confirmed = conf;
  bool frozen = floorFreeze && s.spoke;
  if (!voice && !frozen && !(live && !s.spoke)) {
    float n = 0.98f * s.noise + 0.02f * rms;
    if (floorCap > 0.f && n > floorCap) n = floorCap;
    s.noise = n;
  }
  if (voice && (conf || s.spoke)) {
    s.speechMs += 20;
    s.lastVoice = nowMs;
    if (!s.spoke && s.speechMs >= (uint32_t)minSpeechMs) { s.spoke = true; s.started = true; }
  }
  if (s.spoke && nowMs - s.lastVoice > (uint32_t)endSilenceMs) return VAD_TICK_SIL;
  return VAD_TICK_CONT;
}

// Follow-up floor. The window used to seed the floor at floor_cap and then pull it toward every
// quieter frame, including the person's voice, so the 2x threshold chased the speech and the
// utterance never started (10h52: no continuation turn). A frame at least half as loud as the
// current floor is not a new floor. A clearly quieter frame drops fast, even from floor_cap,
// so the room is visible before the 5 s window ends.
inline float liveFloorUpdate(float noise, float rms, float floorCap, float minAbs) {
  if (floorCap > 0.f && noise > floorCap) noise = floorCap;
  if (rms < 1.f) return noise;
  float seed = minAbs > 0.f ? minAbs * 0.5f : 1.f;
  if (rms > noise * 0.5f) return noise;
  float n = 0.35f * noise + 0.65f * rms;
  if (n < seed) n = seed;
  if (floorCap > 0.f && n > floorCap) n = floorCap;
  return n;
}

// Follow-up upload. peak 32767/32768 is the int16 rail.
// 0.7.2 dropped at 2% of samples on the rail and that ate a real continuation (the server
// saw no follow-up turn). Only a capture dominated by the rail (echo or a broken frame) is dropped.
inline bool followUploadDroppedBy072(int peakAbs, int clipped, int samples) {
  if (samples <= 0) return true;
  if (peakAbs < 32767) return false;
  return clipped * 50 >= samples;
}

inline bool followUploadOk(int peakAbs, int clipped, int samples) {
  if (samples <= 0) return false;
  if (peakAbs < 32767) return true;
  return clipped * 4 < samples;   // keep under 25%; a third or more on the rail is echo
}

// What the device sends after a reply that finished playing. followFlag 1 only when the
// continuation is actually uploaded.
struct FollowSend {
  bool opened;
  bool sent;
  int followFlag;
};

// Continuation channel. 0.7.4 kept the window on the socket when turn_ack did not
// arrive, and the window then ended with no POST. 0.7.7 does what the first
// turn already did: no ack → HTTP. The rail gate in record() still drops an
// echo. Socket down → HTTP. Acked and uplink ws → the socket.
static const int FOLLOW_SEND_NONE = 0;
static const int FOLLOW_SEND_WS = 1;
static const int FOLLOW_SEND_HTTP = 2;

inline int followSendChannel(bool uplinkWs, bool socketUp, bool acked) {
  if (uplinkWs && socketUp && acked) return FOLLOW_SEND_WS;
  return FOLLOW_SEND_HTTP;
}

inline FollowSend followSendDecision(bool followOn, bool playedToEnd, uint32_t headerMs,
                                     bool heardSpeech, int peakAbs, int clipped, int samples) {
  FollowSend s;
  s.opened = false;
  s.sent = false;
  s.followFlag = 0;
  uint32_t w = followUpWindowMs(followOn, playedToEnd, headerMs);
  s.opened = w > 0;
  if (!s.opened || !heardSpeech) return s;
  if (!followUploadOk(peakAbs, clipped, samples)) return s;
  s.sent = true;
  s.followFlag = followUpJsonFlag(true);
  return s;
}
