// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 The Sarandip Casa authors
#pragma once
// v0.7.2: playback of a short WS reply (tts_start / binary / tts_end).
// Host-testable. The 0.7.1 socket path kept a 4096-byte binary buffer and skipped
// anything larger, so a 224 ms or 346 ms PCM frame (7168 and 11072 bytes at
// 16 kHz mono) never reached the speaker. The follow-up mic gate is not allowed
// to stand in for that playback: the buffer stays playable until it has been played.

#include "adpcm.h"

#include <stdio.h>
#include <stdint.h>
#include <string.h>

static const size_t TTS_BIN_MAX_OLD = 4096;
static const size_t TTS_BIN_MAX = 32768;
static const int TTS_PCM_MS_A = 224;   // field, 03/11, first missed reply
static const int TTS_PCM_MS_B = 346;   // field, 03/11, second missed reply

constexpr int ttsPcmBytes(int ms) { return (ms * 16000 / 1000) * 2; }

inline bool ttsFrameFits(size_t len) { return len > 0 && len <= TTS_BIN_MAX; }
inline bool ttsFrameFitsOld(size_t len) { return len > 0 && len <= TTS_BIN_MAX_OLD; }

static_assert(ttsPcmBytes(TTS_PCM_MS_A) == 7168, "224 ms PCM");
static_assert(ttsPcmBytes(TTS_PCM_MS_B) == 11072, "346 ms PCM");
static_assert(ttsPcmBytes(TTS_PCM_MS_A) > TTS_BIN_MAX_OLD, "0.7.1 drops the 224 ms frame");
static_assert(ttsPcmBytes(TTS_PCM_MS_B) > TTS_BIN_MAX_OLD, "0.7.1 drops the 346 ms frame");
static_assert(TTS_BIN_MAX >= 11072 + 16, "S1 header plus the longer field reply");

// WebSocket binary reassembly. first = opcode 2 (not a continuation). fin = FIN bit.
// 1 = message complete (a.n is the size), 0 = need another fragment, -1 = drop.
struct WsAsm { size_t n; size_t cap; bool open; };

inline void wsAsmReset(WsAsm &a) { a.n = 0; a.open = false; }

inline int wsAsmPush(WsAsm &a, size_t fragLen, bool first, bool fin) {
  if (first) { a.n = 0; a.open = true; }
  if (!a.open) return -1;
  if (fragLen > a.cap || a.n > a.cap - fragLen) { wsAsmReset(a); return -1; }
  a.n += fragLen;
  if (!fin) return 0;
  a.open = false;
  return 1;
}

inline int wsAsmWrite(uint8_t *dst, WsAsm &a, const uint8_t *frag, size_t fragLen, bool first, bool fin) {
  if (first) { a.n = 0; a.open = true; }
  if (!a.open || !dst) return -1;
  if (fragLen > a.cap || a.n > a.cap - fragLen) { wsAsmReset(a); return -1; }
  if (frag && fragLen) memcpy(dst + a.n, frag, fragLen);
  a.n += fragLen;
  if (!fin) return 0;
  a.open = false;
  return 1;
}

// Receive state for one reply. A new tts_start replaces a buffer that has not been played.
// Playback does not wait on the follow-up gate; the gate waits on playback.
struct TtsRx {
  bool receiving;
  bool ready;
  bool ended;
  size_t samples;
};

inline void ttsRxStart(TtsRx &t) {
  t.receiving = true;
  t.ready = false;
  t.ended = false;
  t.samples = 0;
}

// Append one complete binary message (already reassembled). Returns samples added, or -1.
// ADPCM with the end bit closes the utterance the same way a tts_end text does.
inline int ttsRxPushFrame(TtsRx &t, int16_t *dst, size_t dstCap, const uint8_t *frame, size_t len) {
  if (!t.receiving || t.ended || !frame || !ttsFrameFits(len)) return -1;
  bool eos = false;
  int ns = 0;
  if (len >= (size_t)ADPCM_HDR && frame[0] == 'S' && frame[1] == 'A') {
    int room = (dst && dstCap > t.samples) ? (int)(dstCap - t.samples) : 0;
    ns = adpcmUnpackFrame(frame, (int)len, (dst && room > 0) ? dst + t.samples : nullptr, room, &eos);
    if (ns < 0) return -1;
  } else {
    const uint8_t *pcm = frame;
    size_t pn = len;
    if (len >= 16 && frame[0] == 0x53 && frame[1] == 0x31) { pcm = frame + 16; pn = len - 16; }
    ns = (int)(pn / 2);
    if (t.samples + (size_t)ns > dstCap) ns = (int)(dstCap - t.samples);
    if (ns > 0 && dst && pcm) memcpy(dst + t.samples, pcm, (size_t)ns * 2);
  }
  t.samples += (size_t)ns;
  if (eos) { t.receiving = false; t.ended = true; t.ready = t.samples > 0; }
  return ns;
}

inline void ttsRxEnd(TtsRx &t) {
  t.receiving = false;
  t.ended = true;
  t.ready = t.samples > 0;
}

inline bool ttsShouldPlay(const TtsRx &t) { return t.ready && t.samples > 0 && t.ended; }

// True while audio is still arriving or is buffered and has not been played.
// followMicOpenAt must see this as "still arriving" so the mic cannot open first.
inline bool ttsBlocksMic(const TtsRx &t, bool playbackFinished) {
  if (t.receiving && !t.ended) return true;
  if (t.ready && !playbackFinished) return true;
  return false;
}

// 0.7.2 stored the whole reply and then played it. Two caps cut a long answer (10h52):
// one websocket message above 32 KB was dropped, and the PCM buffer stopped at 20 s.
static const size_t TTS_SAMPLES_CAP_OLD = 16000u * 20u;
static const size_t TTS_RING_SAMPLES = 1u << 19;   // jitter only; the reply itself is not capped

inline size_t ttsKeptBy072Buffer(size_t samples) {
  return samples > TTS_SAMPLES_CAP_OLD ? TTS_SAMPLES_CAP_OLD : samples;
}
inline bool ttsDroppedBy072Frame(size_t bytes) { return bytes > TTS_BIN_MAX; }

// Streaming reply. Playback starts when the first samples arrive. tts_end only marks
// the end: whatever is still queued is played, nothing is dropped for length.
struct TtsStream {
  size_t received;
  size_t played;
  size_t queued;
  bool ended;
  bool started;
};

inline void ttsStreamReset(TtsStream &s) {
  s.received = 0;
  s.played = 0;
  s.queued = 0;
  s.ended = false;
  s.started = false;
}

inline void ttsStreamPush(TtsStream &s, size_t samples, size_t ringCap) {
  if (!samples) return;
  if (ringCap < 1) ringCap = 1;
  s.received += samples;
  s.queued += samples;
  s.started = true;
  if (s.queued > ringCap) {
    size_t drain = s.queued - ringCap;
    s.played += drain;
    s.queued -= drain;
  }
}

inline void ttsStreamEnd(TtsStream &s) {
  s.ended = true;
  s.played += s.queued;
  s.queued = 0;
}

inline bool ttsPlayedAll(const TtsStream &s) {
  return s.ended && s.queued == 0 && s.played == s.received && s.received > 0;
}

// Mic stays shut until tts_end AND the speaker has drained every sample.
inline bool ttsStreamBlocksMic(const TtsStream &s) { return !s.ended || s.queued > 0; }

// 0.7.4: the filler ("um instante") and the real reply are separate sessions.
// tts_end closes only its own session. final=false (or phase "ack") keeps the mic shut
// and waits TTS_ACK_WAIT_MS for the next tts_start. An unmarked clip of at most
// TTS_ACK_MAX_SAMPLES is treated the same, because the server today does not send the flag.
static const int TTS_FINAL_ABSENT = -1;
static const int TTS_FINAL_NO = 0;
static const int TTS_FINAL_YES = 1;
static const uint32_t TTS_ACK_WAIT_MS = 20000;
static const size_t TTS_ACK_MAX_SAMPLES = 16000u * 3u;

static const int TTS_DROP_NONE = 0;
static const int TTS_DROP_NO_SESSION = 1;
static const int TTS_DROP_CLOSED = 2;
static const int TTS_DROP_DECODE = 3;

struct TtsReply {
  int id;
  int phaseFinal;
  bool explicitFinal;
  bool open;
  bool ended;
  bool waitingNext;
  bool micOpen;
  uint32_t sessions;
  uint32_t framesRx;
  uint32_t framesDrop;
  int dropReason;
  size_t sessionSamples;
  size_t rxSamples;
  size_t played;
  size_t queued;
  uint32_t endAt;
};

inline void ttsReplyReset(TtsReply &r) {
  r.id = 0;
  r.phaseFinal = TTS_FINAL_ABSENT;
  r.explicitFinal = false;
  r.open = false;
  r.ended = false;
  r.waitingNext = false;
  r.micOpen = false;
  r.sessions = 0;
  r.framesRx = 0;
  r.framesDrop = 0;
  r.dropReason = TTS_DROP_NONE;
  r.sessionSamples = 0;
  r.rxSamples = 0;
  r.played = 0;
  r.queued = 0;
  r.endAt = 0;
}

inline bool ttsEqPhase(const char *s, const char *lit) {
  if (!s || !lit) return false;
  while (*s == ' ' || *s == '\t') s++;
  while (*lit) {
    char c = *s;
    if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    if (!c || c != *lit) return false;
    s++;
    lit++;
  }
  while (*s == ' ' || *s == '\t') s++;
  return *s == '\0';
}

// phase "ack" / "final" wins over the numeric flag. Absent both → TTS_FINAL_ABSENT.
inline int ttsClassifyFinal(int finalField, const char *phase) {
  if (ttsEqPhase(phase, "ack") || ttsEqPhase(phase, "filler")) return TTS_FINAL_NO;
  if (ttsEqPhase(phase, "final") || ttsEqPhase(phase, "reply") || ttsEqPhase(phase, "response")) return TTS_FINAL_YES;
  if (finalField == 0) return TTS_FINAL_NO;
  if (finalField == 1) return TTS_FINAL_YES;
  return TTS_FINAL_ABSENT;
}

inline void ttsReplyStart(TtsReply &r, int id, int finalFlag) {
  r.id = id > 0 ? id : r.id + 1;
  r.sessions++;
  r.open = true;
  r.ended = false;
  r.sessionSamples = 0;
  r.waitingNext = false;
  r.micOpen = false;
  r.endAt = 0;
  if (finalFlag == TTS_FINAL_YES || finalFlag == TTS_FINAL_NO) {
    r.explicitFinal = true;
    r.phaseFinal = finalFlag;
  } else {
    r.explicitFinal = false;
    r.phaseFinal = TTS_FINAL_ABSENT;
  }
}

inline void ttsReplyEnd(TtsReply &r, int finalFlag, uint32_t now) {
  if (r.sessions == 0) ttsReplyStart(r, 1, TTS_FINAL_ABSENT);
  r.ended = true;
  r.endAt = now;
  if (finalFlag == TTS_FINAL_YES || finalFlag == TTS_FINAL_NO) {
    r.explicitFinal = true;
    r.phaseFinal = finalFlag;
  }
  r.waitingNext = false;
  r.micOpen = false;
  if (r.phaseFinal == TTS_FINAL_NO) r.waitingNext = true;
  else if (!r.explicitFinal && r.sessionSamples > 0 && r.sessionSamples <= TTS_ACK_MAX_SAMPLES) r.waitingNext = true;
}

inline void ttsReplyAudio(TtsReply &r, size_t samples) {
  if (!samples) return;
  if (r.micOpen) {
    r.framesDrop++;
    r.dropReason = TTS_DROP_CLOSED;
    return;
  }
  if (r.sessions == 0) {
    r.framesDrop++;
    r.dropReason = TTS_DROP_NO_SESSION;
    return;
  }
  // Ack already finished and audio arrives with no new tts_start: it is the reply.
  if (r.ended && r.waitingNext && r.sessionSamples > 0) ttsReplyStart(r, r.id + 1, TTS_FINAL_ABSENT);
  r.sessionSamples += samples;
  r.rxSamples += samples;
  r.queued += samples;
  r.framesRx++;
}

inline void ttsReplyPlayed(TtsReply &r, size_t samples) {
  if (samples > r.queued) samples = r.queued;
  r.queued -= samples;
  r.played += samples;
}

inline void ttsReplyDrain(TtsReply &r) { ttsReplyPlayed(r, r.queued); }

// Session is finished and no further reply is expected. The ring may still be full.
inline bool ttsReplyReady(const TtsReply &r, uint32_t now) {
  if (r.sessions == 0 || !r.ended) return false;
  if (r.sessionSamples == 0) return false;
  if (r.phaseFinal == TTS_FINAL_NO || r.waitingNext) {
    if (!r.endAt || (uint32_t)(now - r.endAt) < TTS_ACK_WAIT_MS) return false;
  }
  return true;
}

inline void ttsReplyTick(TtsReply &r, uint32_t now) {
  r.micOpen = ttsReplyReady(r, now) && r.queued == 0;
  if (r.micOpen) r.waitingNext = false;
}

inline int ttsStatJson(char *dst, int cap, const TtsReply &r) {
  if (!dst || cap <= 0) return 0;
  return snprintf(dst, (size_t)cap,
                  "\"tts_sid\":%d,\"tts_sessions\":%u,\"tts_frames\":%u,\"tts_play\":%u,\"tts_drop\":%u,\"tts_drop_reason\":%d",
                  r.id, r.sessions, r.framesRx, (unsigned)r.played, r.framesDrop, r.dropReason);
}

// Incremental decoder for one websocket binary message (raw PCM, S1+PCM, or ADPCM).
// A message may be larger than any scratch buffer: *used stops on a sample boundary
// when dst is full, and the next call continues. No total-size cap.
struct TtsDecode {
  uint8_t hdr[16];
  int hdrHave;
  int hdrPos;
  bool decided;
  bool adpcm;
  bool eos;
  int odd;
  uint8_t frame[2048];
  int frameN;
};

inline void ttsDecodeReset(TtsDecode &d) {
  d.hdrHave = 0;
  d.hdrPos = 0;
  d.decided = false;
  d.adpcm = false;
  d.eos = false;
  d.odd = -1;
  d.frameN = 0;
}

inline int ttsDecode(TtsDecode &d, const uint8_t *in, size_t len, bool fin,
                     int16_t *dst, size_t dstCap, size_t *used) {
  size_t i = 0, outN = 0;
  if (used) *used = 0;
  while (i < len || fin) {
    if (!d.decided) {
      if (i < len && d.hdrHave < 16) { d.hdr[d.hdrHave++] = in[i++]; continue; }
      bool sa = d.hdrHave >= 2 && d.hdr[0] == 'S' && d.hdr[1] == 'A';
      bool s1 = d.hdrHave >= 16 && d.hdr[0] == 0x53 && d.hdr[1] == 0x31;
      if (sa) {
        d.decided = true;
        d.adpcm = true;
        memcpy(d.frame, d.hdr, (size_t)d.hdrHave);
        d.frameN = d.hdrHave;
        continue;
      }
      if (s1) { d.decided = true; d.hdrPos = d.hdrHave; continue; }
      if (d.hdrHave >= 16 || (fin && i >= len && d.hdrHave >= 2)) {
        d.decided = true;
        d.hdrPos = 0;
        continue;
      }
      break;
    }
    if (!d.adpcm && d.hdrPos < d.hdrHave) {
      uint8_t b = d.hdr[d.hdrPos];
      if (d.odd < 0) { d.odd = b; d.hdrPos++; continue; }
      if (outN >= dstCap) break;
      if (dst) dst[outN] = (int16_t)(d.odd | ((int)b << 8));
      outN++;
      d.odd = -1;
      d.hdrPos++;
      continue;
    }
    if (d.adpcm) {
      while (i < len && d.frameN < 16) d.frame[d.frameN++] = in[i++];
      if (d.frameN < 16) break;
      int samples = d.frame[10] | (d.frame[11] << 8);
      int payload = d.frame[12] | (d.frame[13] << 8);
      int need = 16 + payload;
      if (samples < 0 || samples > 2000 || payload < 0 || payload > 1000 || need > (int)sizeof d.frame) {
        if (used) *used = i;
        return -1;
      }
      while (i < len && d.frameN < need) d.frame[d.frameN++] = in[i++];
      if (d.frameN < need) break;
      if (outN + (size_t)samples > dstCap) {
        if (used) *used = i;
        return -1;
      }
      bool eos = false;
      int ns = adpcmUnpackFrame(d.frame, need, dst ? dst + outN : nullptr, (int)(dstCap - outN), &eos);
      if (ns < 0) { if (used) *used = i; return -1; }
      if (eos) d.eos = true;
      outN += (size_t)ns;
      d.frameN = 0;
      if (i >= len) break;
      continue;
    }
    if (i >= len) break;
    uint8_t b = in[i];
    if (d.odd < 0) { d.odd = b; i++; continue; }
    if (outN >= dstCap) break;
    if (dst) dst[outN] = (int16_t)(d.odd | ((int)b << 8));
    outN++;
    d.odd = -1;
    i++;
  }
  if (used) *used = i;
  return (int)outN;
}
