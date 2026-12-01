// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 The Sarandip Casa authors
// Device WebSocket (protocol sarandip-ws-1) and late-reply logic that can be tested on the host. No Arduino here.
//   - wsParseHeader: RFC 6455 frame header (server -> device), with the checks the firmware applies.
//   - LateReply: state machine for a late reply (tts_start / binary PCM / tts_end) outside a turn.
//   - LateWait: the waiting LED after X-Sarandip-Late-Reply: 1.
//   - wsLongBackoff: 401/403 on the upgrade and close 4400/4401/4403 wait 5 min; 4000 reconnects normally.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// ---------- frames ----------
struct WsHdr {
  uint8_t op;        // raw opcode (0 = continuation)
  bool fin;
  bool masked;
  uint8_t rsv;       // RSV1-3 bits (no extension negotiated: must be 0)
  uint64_t len;
  uint8_t mask[4];
  size_t hdrLen;     // 2..14
};

// Header length of the frame, from the 2nd byte only.
inline size_t wsHeaderNeed(uint8_t b1) {
  uint8_t l = b1 & 0x7F;
  return 2 + (l == 126 ? 2 : l == 127 ? 8 : 0) + ((b1 & 0x80) ? 4 : 0);
}

enum { WS_HDR_NEED_MORE = 0, WS_HDR_ERROR = -1 };

// > 0: complete header (its size). 0: need more bytes. -1: protocol error (close with 1002).
inline int wsParseHeader(const uint8_t *b, size_t n, WsHdr &h) {
  if (!b || n < 2) return WS_HDR_NEED_MORE;
  size_t need = wsHeaderNeed(b[1]);
  if (n < need) return WS_HDR_NEED_MORE;
  h.fin = (b[0] & 0x80) != 0;
  h.rsv = (b[0] >> 4) & 0x07;
  h.op = b[0] & 0x0F;
  h.masked = (b[1] & 0x80) != 0;
  uint8_t l7 = b[1] & 0x7F;
  size_t p = 2;
  if (l7 == 126) { h.len = ((uint64_t)b[2] << 8) | b[3]; p = 4; }
  else if (l7 == 127) {
    if (b[2] & 0x80) return WS_HDR_ERROR;            // top bit of the 64-bit length must be 0
    h.len = 0; for (int i = 0; i < 8; i++) h.len = (h.len << 8) | b[2 + i]; p = 10;
  } else h.len = l7;
  if (h.masked) { memcpy(h.mask, b + p, 4); p += 4; } else memset(h.mask, 0, 4);
  h.hdrLen = p;
  if (h.rsv) return WS_HDR_ERROR;
  bool control = h.op >= 8;
  if ((h.op >= 3 && h.op <= 7) || h.op >= 11) return WS_HDR_ERROR;   // opcode reservado
  if (control && (h.len > 125 || !h.fin)) return WS_HDR_ERROR;      // control: <= 125 B and not fragmented
  return (int)p;
}

// ---------- reconnect policy ----------
static const uint32_t WS_LONG_BACKOFF_MS = 300000;   // 5 min
inline bool wsLongBackoff(int upgradeHttpCode, int closeCode) {
  if (upgradeHttpCode == 401 || upgradeHttpCode == 403) return true;   // token/device rejeitado no upgrade
  return closeCode == 4400 || closeCode == 4401 || closeCode == 4403;
}
// 4000 (replaced) e quedas comuns: backoff normal 1..30 s.

// ---------- resposta tardia ----------
static const uint32_t LR_FRAME_BYTES = 8192;          // nominal server frame size (256 ms)
static const uint32_t LR_FRAME_MAX = 32768;           // firmware TTS_BIN_MAX
static const uint32_t LR_STALE_MS = 8000;             // no tts_end and no audio for 8 s with an empty ring: end
static const uint32_t LATE_WAIT_MS = 120000;          // waiting LED: up to 120 s

enum LrState { LR_IDLE = 0, LR_RECEIVING = 1, LR_PLAYING = 2 };
enum LrStartAction { LR_ACCEPT = 0, LR_QUEUE = 1, LR_DROP_MUTED = 2, LR_DROP_TURN = 3, LR_DROP_FORMAT = 4 };

struct LateReply {
  int state;
  bool turnClaimed;      // loop claimed a turn (wake/button): a late reply arriving now is dropped
  bool dropping;         // the incoming stream is dropped until tts_end
  int openStreams;       // accepted (or queued) tts_start without tts_end yet
  int stream;
  char turnId[24];
  uint32_t lastRxMs;
  uint32_t bytesIn, frames, framesOdd, framesBig;
  uint32_t accepted, queued, dropMuted, dropTurn, dropFormat, played, stopped;
};

inline void lrInit(LateReply &r) { memset(&r, 0, sizeof r); }

inline bool lrFormatOk(const char *format, int sampleRate) {
  if (format && format[0] && strcmp(format, "pcm_s16le") != 0) return false;
  if (sampleRate > 0 && sampleRate != 16000) return false;
  return true;   // missing fields: the protocol always sends PCM16 16 kHz
}

// tts_start. deviceIdle = ST_IDLE (outside a turn). Documented choice: a tts_start while another late reply
// plays is QUEUED (its PCM goes to the same ring, after the current one). A turn in progress drops it.
inline int lrOnStart(LateReply &r, bool muted, bool deviceIdle, bool formatOk, int stream, const char *turnId, uint32_t now) {
  if (!formatOk) { r.dropping = true; r.dropFormat++; return LR_DROP_FORMAT; }
  if (muted) { r.dropping = true; r.dropMuted++; return LR_DROP_MUTED; }
  if (r.state != LR_IDLE) {
    r.openStreams++; r.queued++; r.dropping = false; r.lastRxMs = now;
    return LR_QUEUE;
  }
  if (r.turnClaimed || !deviceIdle) { r.dropping = true; r.dropTurn++; return LR_DROP_TURN; }
  r.state = LR_RECEIVING; r.openStreams = 1; r.dropping = false; r.stream = stream; r.lastRxMs = now;
  r.turnId[0] = 0; if (turnId) { strncpy(r.turnId, turnId, sizeof r.turnId - 1); r.turnId[sizeof r.turnId - 1] = 0; }
  r.accepted++;
  return LR_ACCEPT;
}

// Binary frame: true = push the PCM into the ring.
inline bool lrOnBinary(LateReply &r, size_t len, uint32_t now) {
  if (r.dropping || r.state == LR_IDLE || r.openStreams <= 0 || len == 0) return false;
  r.frames++; r.bytesIn += (uint32_t)len; r.lastRxMs = now;
  if (len & 1) r.framesOdd++;
  if (len > LR_FRAME_BYTES) r.framesBig++;
  return true;
}

inline void lrOnEnd(LateReply &r, uint32_t now) {
  if (r.dropping) { r.dropping = false; return; }
  if (r.openStreams > 0) r.openStreams--;
  r.lastRxMs = now;
}

// O loop liga o alto-falante.
inline void lrOnSpeakerOn(LateReply &r) { if (r.state == LR_RECEIVING) r.state = LR_PLAYING; }

// Finished? (every tts_end arrived and the ring drained, or the stream died: empty ring and nothing for LR_STALE_MS)
inline bool lrDone(const LateReply &r, bool ringEmpty, uint32_t now) {
  if (r.state == LR_IDLE) return false;
  if (!ringEmpty) return false;
  if (r.openStreams == 0) return true;
  return (uint32_t)(now - r.lastRxMs) >= LR_STALE_MS;
}

inline void lrFinish(LateReply &r) { r.state = LR_IDLE; r.openStreams = 0; r.played++; }

// Mute or button midway: stop and drop the rest of the current stream until tts_end.
inline void lrStop(LateReply &r) {
  bool open = r.openStreams > 0;
  r.state = LR_IDLE; r.openStreams = 0; r.dropping = open; r.stopped++;
}

// The WS dropped: nothing more arrives for open streams; what is already in the ring still plays.
inline void lrOnWsDown(LateReply &r) { r.openStreams = 0; r.dropping = false; }

// Turn claim by loop. false = a late reply is in progress (play it first).
inline bool lrClaimTurn(LateReply &r) {
  if (r.state != LR_IDLE) return false;
  r.turnClaimed = true; return true;
}
inline void lrReleaseTurn(LateReply &r) { r.turnClaimed = false; }

// ---------- LED de espera ("Deixa comigo") ----------
struct LateWait {
  bool active;
  uint32_t until;
  char turnId[24];
};
inline void lwArm(LateWait &w, const char *turnId, uint32_t now) {
  w.active = true; w.until = now + LATE_WAIT_MS; w.turnId[0] = 0;
  if (turnId) { strncpy(w.turnId, turnId, sizeof w.turnId - 1); w.turnId[sizeof w.turnId - 1] = 0; }
}
inline bool lwActive(LateWait &w, uint32_t now) {
  if (w.active && (int32_t)(now - w.until) >= 0) w.active = false;
  return w.active;
}
// tts_start arrived: clear if it is the expected turn (or if either side has no turn_id).
inline void lwOnStart(LateWait &w, const char *turnId) {
  if (!w.active) return;
  if (!w.turnId[0] || !turnId || !turnId[0] || strcmp(w.turnId, turnId) == 0) w.active = false;
}
// Muted: the server answers 409 to /bloco/reply and no audio comes; stop waiting.
inline void lwCancel(LateWait &w) { w.active = false; }

// Value of the X-Sarandip-Late-Reply header.
inline bool lateReplyHeaderOn(const char *v) {
  if (!v) return false;
  while (*v == ' ' || *v == '\t') v++;
  return v[0] == '1' && (v[1] == 0 || v[1] == ' ' || v[1] == '\r' || v[1] == '\t');
}

// The server turn_id goes back in tts_played: only [A-Za-z0-9_-], up to 23 chars; otherwise empty.
inline void lrSafeId(char *dst, size_t cap, const char *src) {
  if (!dst || !cap) return;
  dst[0] = 0;
  if (!src) return;
  size_t i = 0;
  for (; src[i]; i++) {
    char c = src[i];
    bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
    if (!ok || i + 1 >= cap) { dst[0] = 0; return; }
    dst[i] = c;
  }
  dst[i] = 0;
}
