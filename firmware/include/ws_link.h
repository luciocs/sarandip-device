// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 The Sarandip Casa authors
#pragma once
// WebSocket keepalive, turn headers and the wake clip that goes out before the
// question. Host-testable. Does not touch the wake model, VAD or mic gate.
//
// Order on a wake turn: turn_start → turn_ack → text wake_pcm → raw PCM16
// → SA frames. The text is exactly {"v":1,"type":"wake_pcm","sample_rate":16000}.
// The binary is little-endian PCM16 with no header (device cap 2 s /
// 32000 samples; the server accepts up to 256 KiB and assumes 16 kHz).
// Application pong is exactly {"v":1,"type":"pong"}.

#include "uplink.h"
#include "turn_policy.h"

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

static const uint32_t WS_PROTO_PING_MS = 15000;
static const uint32_t WS_RX_STALE_MS = 60000;
static const uint32_t WS_HEARTBEAT_MS = 30000;
static const uint32_t WS_TURN_ACK_MS = 1500;
static const uint32_t WS_BACKOFF_MIN_MS = 1000;
static const uint32_t WS_BACKOFF_MAX_MS = 30000;
static const int WS_OP_PING = 0x9;
static const int WS_OP_PONG = 0xA;

static const uint32_t WAKE_PCM_RATE = 16000;
static const size_t WAKE_PCM_MAX_SAMPLES = 32000;   // 2 s at 16 kHz

// Exact application frames. No device_id, seq or ts.
inline const char *wsAppPongJson() { return "{\"v\":1,\"type\":\"pong\"}"; }
inline const char *wsWakePcmText() { return "{\"v\":1,\"type\":\"wake_pcm\",\"sample_rate\":16000}"; }

inline const char *wsCancelReasonNoAck() { return "no_ack"; }
inline const char *wsCancelReasonWakeQueue() { return "wake_queue_full"; }

// First turn (not a continuation). Ack inside 1.5 s streams; otherwise the
// existing HTTP multipart runs and the socket turn is cancelled first.
inline int firstTurnChannel(int uplink, bool socketUp, bool acked) {
  if (shouldStreamTurn(uplink, socketUp) && acked) return TURN_UPLINK_WS;
  return TURN_UPLINK_HTTP;
}

inline uint32_t turnAckWaitMs(bool follow) { return follow ? 3000u : WS_TURN_ACK_MS; }

// A finished socket turn is not posted again. 204 no_keyword is one of those.
inline bool sameTurnHttpAfterWs(int code) {
  (void)code;
  return false;
}

inline bool wsTriggerOk(const char *trigger) {
  return trigger && (strcmp(trigger, "wake") == 0 || strcmp(trigger, "button") == 0 ||
                     strcmp(trigger, "continuation") == 0);
}

// follow-up → continuation. Wake word → wake. Button, and the local
// barge-in listen start, → button (the server skips its wake-word check).
inline const char *wsTurnTrigger(bool follow, const char *why) {
  if (follow) return "continuation";
  if (why && strcmp(why, "wake") == 0) return "wake";
  return "button";
}

inline bool wsTurnIsContinuation(const char *trigger) {
  return trigger && strcmp(trigger, "continuation") == 0;
}

// "trigger":"wake" | "button" | "continuation" inside turn_start.
inline int wsTriggerField(char *dst, int cap, const char *trigger) {
  if (!dst || cap < 1 || !wsTriggerOk(trigger)) return -1;
  return snprintf(dst, (size_t)cap, "\"trigger\":\"%s\"", trigger);
}

// Same envelope wsSendJson writes. extra empty → no trailing comma.
inline int wsTextEnvelope(char *dst, int cap, const char *type, const char *deviceId,
                          uint32_t seq, uint32_t ts, const char *extra) {
  if (!dst || cap < 1 || !type || !deviceId) return -1;
  if (extra && *extra) {
    return snprintf(dst, (size_t)cap,
                    "{\"v\":1,\"type\":\"%s\",\"device_id\":\"%s\",\"seq\":%lu,\"ts\":%lu,%s}",
                    type, deviceId, (unsigned long)seq, (unsigned long)ts, extra);
  }
  return snprintf(dst, (size_t)cap,
                  "{\"v\":1,\"type\":\"%s\",\"device_id\":\"%s\",\"seq\":%lu,\"ts\":%lu}",
                  type, deviceId, (unsigned long)seq, (unsigned long)ts);
}

// Fields after the envelope comma. stat is the tts_* fragment, already formatted.
inline int wsTurnStartExtra(char *dst, int cap, const char *trigger, int followUp,
                            float score, int hi, float cut, const char *stat) {
  if (!dst || cap < 1 || !wsTriggerOk(trigger) || !stat) return -1;
  return snprintf(dst, (size_t)cap,
                  "\"follow_up\":%d,\"trigger\":\"%s\",\"format\":\"ima_adpcm\",\"sample_rate\":16000,\"wake_score\":%.3f,\"wake_hi\":%d,\"wake_cut\":%.3f,%s",
                  followUp, trigger, score, hi, cut, stat);
}

// 0.7.6 stored this extra in char[200] and strlcpy kept 199 bytes. With the
// counters at zero the extra is already 209 (wake), 211 (button) and 217
// (continuation). The slot is the 560-byte buffer the turn assembles.
static const int WS_CTRL_EXTRA_076 = 200;
static const int WS_CTRL_EXTRA = 560;
static const int WS_CTRL_TYPE = 16;

struct WsCtrl {
  char type[WS_CTRL_TYPE];
  char extra[WS_CTRL_EXTRA];
};

inline void wsCtrlClear(WsCtrl *m) {
  if (!m) return;
  m->type[0] = 0;
  m->extra[0] = 0;
}

// Copies a whole control into the queue slot. A value that does not fit is
// not written: the slot is cleared and *overflow grows. Never a cut string.
inline int wsCtrlStore(WsCtrl *m, const char *type, const char *extra, uint32_t *overflow) {
  if (!m || !type || !type[0]) return -1;
  size_t tl = strlen(type);
  size_t el = extra ? strlen(extra) : 0;
  if (tl >= (size_t)WS_CTRL_TYPE || el >= (size_t)WS_CTRL_EXTRA) {
    wsCtrlClear(m);
    if (overflow) (*overflow)++;
    return -1;
  }
  memcpy(m->type, type, tl + 1);
  if (el) memcpy(m->extra, extra, el + 1);
  else m->extra[0] = 0;
  return (int)el;
}

// Same bytes wsSendJson sends. Refuses a frame that would not fit, or one
// whose extra did not survive whole.
inline int wsCtrlJson(char *dst, int cap, const WsCtrl *m, const char *deviceId,
                      uint32_t seq, uint32_t ts) {
  if (!dst || cap < 1 || !m || !m->type[0]) return -1;
  const char *extra = m->extra[0] ? m->extra : nullptr;
  int n = wsTextEnvelope(dst, cap, m->type, deviceId, seq, ts, extra);
  if (n < 1 || n >= cap || dst[n - 1] != '}') return -1;
  if (extra && !strstr(dst, extra)) return -1;
  return n;
}

// Producer the firmware queues: turn_start extra, then the slot. -1 counts
// an overflow and leaves the slot empty.
inline int wsQueueTurnStart(WsCtrl *slot, const char *trigger, int followUp,
                            float score, int hi, float cut, const char *stat,
                            uint32_t *overflow) {
  char extra[WS_CTRL_EXTRA];
  int en = wsTurnStartExtra(extra, (int)sizeof extra, trigger, followUp, score, hi, cut, stat ? stat : "");
  if (en < 0 || en >= (int)sizeof extra) {
    wsCtrlClear(slot);
    if (overflow) (*overflow)++;
    return -1;
  }
  if (wsCtrlStore(slot, "turn_start", extra, overflow) < 0) return -1;
  return en;
}

inline int wsTurnStartJson(char *dst, int cap, const char *deviceId, uint32_t seq, uint32_t ts,
                           const char *trigger, int followUp, float score, int hi, float cut,
                           const char *stat) {
  char extra[WS_CTRL_EXTRA];
  int en = wsTurnStartExtra(extra, (int)sizeof extra, trigger, followUp, score, hi, cut, stat);
  if (en < 0 || en >= (int)sizeof extra) return -1;
  return wsTextEnvelope(dst, cap, "turn_start", deviceId, seq, ts, extra);
}

inline int wsOverflowStatus(char *dst, int cap, uint32_t n) {
  if (!dst || cap < 1) return -1;
  int k = snprintf(dst, (size_t)cap, "\"ws_ctrl_overflow\":%lu", (unsigned long)n);
  if (k < 0 || k >= cap) return -1;
  return k;
}

// Mic ring the question is taken from. Same sizes as the firmware ring.
static const uint32_t QUESTION_RING = 32768;
static const uint32_t QUESTION_FRAME = 320;

struct MicKeep {
  uint32_t cursor;
  size_t kept;
  size_t cap;
  uint32_t dropped;
};

inline void micKeepBegin(MicKeep &k, uint32_t ringPos, size_t cap) {
  k.cursor = ringPos;
  k.kept = 0;
  k.cap = cap;
  k.dropped = 0;
}

// Copies whole frames from the ring into dst. Samples the ring has already
// overwritten are counted in dropped and are not invented. A full dst stops
// the copy instead of cutting a frame in half.
inline size_t micKeepPull(MicKeep &k, int16_t *dst, const int16_t *ring, uint32_t ringCap,
                          uint32_t writePos, uint32_t frame) {
  if (!dst || !ring || ringCap < 2 || !frame) return 0;
  uint32_t avail = writePos - k.cursor;
  if (avail >= ringCap) {
    uint32_t lost = avail - (ringCap - 1);
    k.dropped += lost;
    k.cursor += lost;
    avail = ringCap - 1;
  }
  uint32_t whole = (avail / frame) * frame;
  size_t room = k.cap > k.kept ? k.cap - k.kept : 0;
  room = (room / frame) * frame;
  if (!whole || !room) {
    if (!room && whole) {
      k.dropped += whole;
      k.cursor += whole;
    }
    return 0;
  }
  size_t take = whole < (uint32_t)room ? (size_t)whole : room;
  for (size_t i = 0; i < take; i++) dst[k.kept + i] = ring[(k.cursor + (uint32_t)i) % ringCap];
  k.kept += take;
  k.cursor += (uint32_t)take;
  return take;
}

// prefix is "X-Sarandip". Continuation keeps X-Sarandip-Follow-Up: 1.
inline int httpTurnHeadersPrefixed(char *dst, int cap, const char *prefix, const char *trigger,
                                   bool follow, bool withWake, float score, int hi, float cut) {
  if (!dst || cap < 1 || !prefix || !prefix[0] || !wsTriggerOk(trigger)) return -1;
  int n = 0;
  if (withWake) {
    int k = snprintf(dst + n, (size_t)(cap - n),
                     "%s-Wake-Score: %.3f\r\n%s-Wake-Hi: %d\r\n%s-Wake-Cut: %.3f\r\n",
                     prefix, score, prefix, hi, prefix, cut);
    if (k < 0 || k >= cap - n) return -1;
    n += k;
  }
  if (follow) {
    int k = snprintf(dst + n, (size_t)(cap - n), "%s", FOLLOW_REQ_HEADER);
    if (k < 0 || k >= cap - n) return -1;
    n += k;
  }
  int k = snprintf(dst + n, (size_t)(cap - n), "%s-Trigger: %s\r\n", prefix, trigger);
  if (k < 0 || k >= cap - n) return -1;
  return n + k;
}

// Same text as the hello fw_version. Only GET /bloco/config and POST /bloco/turn.
inline bool httpPathCarriesFirmware(const char *path) {
  return path && (strcmp(path, "/bloco/config") == 0 || strcmp(path, "/bloco/turn") == 0);
}

inline int httpFirmwareHeader(char *dst, int cap, const char *version) {
  if (!dst || cap < 1 || !version || !*version) return -1;
  for (const char *p = version; *p; p++) {
    if (*p == '\r' || *p == '\n') return -1;
  }
  int n = snprintf(dst, (size_t)cap, "X-Sarandip-Firmware: %s\r\n", version);
  if (n < 0 || n >= cap) return -1;
  return n;
}

// Firmware line (X-Sarandip-Firmware) + prefixed Trigger and Wake-Score/Hi/Cut.
inline int httpTurnWithFirmwarePrefixed(char *dst, int cap, const char *version, const char *prefix,
                                        const char *trigger, bool follow, bool withWake,
                                        float score, int hi, float cut) {
  int n = httpFirmwareHeader(dst, cap, version);
  if (n < 0) return -1;
  int k = httpTurnHeadersPrefixed(dst + n, cap - n, prefix, trigger, follow, withWake, score, hi, cut);
  if (k < 0) return -1;
  return n + k;
}

// Wake clip only for trigger wake, and only when the multipart clip exists.
// Button and continuation stay without wake_pcm.
inline bool wakePcmGoesBeforeSa(const char *trigger, size_t wakeSamples) {
  return trigger && strcmp(trigger, "wake") == 0 && wakeSamples > 0;
}

inline int wsControlReplyOp(int op) { return op == WS_OP_PING ? WS_OP_PONG : -1; }

inline bool wsIsAppPing(const char *type) {
  return type && type[0] == 'p' && type[1] == 'i' && type[2] == 'n' && type[3] == 'g' && type[4] == '\0';
}

inline bool wsIsAppPong(const char *type) {
  return type && type[0] == 'p' && type[1] == 'o' && type[2] == 'n' && type[3] == 'g' && type[4] == '\0';
}

inline bool wsAppKeepalive(const char *type) { return wsIsAppPing(type) || wsIsAppPong(type); }

inline bool wsLinkStale(uint32_t lastRxMs, uint32_t nowMs) {
  return (uint32_t)(nowMs - lastRxMs) >= WS_RX_STALE_MS;
}

inline bool wsProtoPingDue(uint32_t lastPingMs, uint32_t nowMs) {
  return (uint32_t)(nowMs - lastPingMs) >= WS_PROTO_PING_MS;
}

inline bool wsHeartbeatDue(uint32_t lastHbMs, uint32_t nowMs) {
  return (uint32_t)(nowMs - lastHbMs) >= WS_HEARTBEAT_MS;
}

inline uint32_t wsBackoffNext(uint32_t ms) {
  if (ms < WS_BACKOFF_MIN_MS) ms = WS_BACKOFF_MIN_MS;
  uint64_t n = (uint64_t)ms * 2u;
  if (n > WS_BACKOFF_MAX_MS) n = WS_BACKOFF_MAX_MS;
  return (uint32_t)n;
}

// Raw PCM16 little-endian. No magic, no header. Returns bytes, or -1.
inline int wakePcmFrameBytes(size_t samples) {
  if (samples == 0 || samples > WAKE_PCM_MAX_SAMPLES) return -1;
  return (int)samples * 2;
}

inline int wakePcmPack(uint8_t *dst, int cap, const int16_t *pcm, size_t samples) {
  int total = wakePcmFrameBytes(samples);
  if (total < 0 || !dst || cap < total || !pcm) return -1;
  for (size_t i = 0; i < samples; i++) {
    uint16_t s = (uint16_t)pcm[i];
    dst[i * 2] = (uint8_t)(s & 255);
    dst[i * 2 + 1] = (uint8_t)((s >> 8) & 255);
  }
  return total;
}

// Sample count, or -1. pcm may be null to validate only. Odd lengths fail.
inline int wakePcmUnpack(const uint8_t *frm, int len, int16_t *pcm, int cap) {
  if (!frm || len < 2 || (len & 1)) return -1;
  int n = len / 2;
  if ((size_t)n > WAKE_PCM_MAX_SAMPLES) return -1;
  if (!pcm) return n;
  if (n > cap) return -1;
  for (int i = 0; i < n; i++) pcm[i] = (int16_t)(frm[i * 2] | (frm[i * 2 + 1] << 8));
  return n;
}
