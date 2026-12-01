// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 The Sarandip Casa authors
#pragma once
// IMA ADPCM (16 kHz mono) for Sarandip fase 3.5. Each frame is independently
// decodable: the header carries the predictor and step index from BEFORE the
// samples. Host-testable; no Arduino.

#include <stdint.h>
#include <stddef.h>

struct AdpcmState { int32_t pred; int idx; };

static const int ADPCM_STEP[89] = {
  7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
  50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307,
  337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
  2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
  15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767
};
static const int ADPCM_INDEX[16] = {
  -1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8
};

static const int ADPCM_HDR = 16;
static const uint16_t ADPCM_FRAME_SAMPLES = 1600;   // 100 ms at 16 kHz

inline int16_t adpcmClamp16(int v) {
  if (v > 32767) return 32767;
  if (v < -32768) return -32768;
  return (int16_t)v;
}

inline uint8_t adpcmEncodeNibble(AdpcmState &st, int16_t sample) {
  int step = ADPCM_STEP[st.idx];
  int diff = (int)sample - st.pred;
  uint8_t nibble = 0;
  if (diff < 0) { nibble = 8; diff = -diff; }
  int vp = step >> 3;
  if (diff >= step) { nibble |= 4; diff -= step; vp += step; }
  if (diff >= (step >> 1)) { nibble |= 2; diff -= step >> 1; vp += step >> 1; }
  if (diff >= (step >> 2)) { nibble |= 1; vp += step >> 2; }
  if (nibble & 8) st.pred -= vp; else st.pred += vp;
  st.pred = adpcmClamp16(st.pred);
  st.idx += ADPCM_INDEX[nibble & 15];
  if (st.idx < 0) st.idx = 0;
  if (st.idx > 88) st.idx = 88;
  return nibble & 15;
}

inline int16_t adpcmDecodeNibble(AdpcmState &st, uint8_t nibble) {
  int step = ADPCM_STEP[st.idx];
  int vp = step >> 3;
  if (nibble & 4) vp += step;
  if (nibble & 2) vp += step >> 1;
  if (nibble & 1) vp += step >> 2;
  if (nibble & 8) st.pred -= vp; else st.pred += vp;
  st.pred = adpcmClamp16(st.pred);
  st.idx += ADPCM_INDEX[nibble & 15];
  if (st.idx < 0) st.idx = 0;
  if (st.idx > 88) st.idx = 88;
  return (int16_t)st.pred;
}

inline void adpcmEncode(AdpcmState &st, const int16_t *pcm, int n, uint8_t *out) {
  for (int i = 0; i < n; i += 2) {
    uint8_t lo = adpcmEncodeNibble(st, pcm[i]);
    uint8_t hi = (i + 1 < n) ? adpcmEncodeNibble(st, pcm[i + 1]) : 0;
    out[i >> 1] = (uint8_t)(lo | (hi << 4));
  }
}

inline void adpcmDecode(AdpcmState &st, const uint8_t *in, int n, int16_t *pcm) {
  for (int i = 0; i < n; i++) {
    uint8_t b = in[i >> 1];
    uint8_t nib = (i & 1) ? (b >> 4) : (b & 0x0F);
    pcm[i] = adpcmDecodeNibble(st, nib);
  }
}

// Binary frame, little-endian:
// 0-1 magic 'S''A', 2 version 1, 3 flags (bit0 = end of utterance),
// 4-5 seq, 6-7 predictor before this frame, 8 step index, 9 reserved,
// 10-11 sample count, 12-13 payload bytes, 14-15 reserved, then nibbles
// (low nibble = first sample). Returns bytes written, or -1.
inline int adpcmPackFrame(uint8_t *dst, int cap, uint16_t seq, const int16_t *pcm, int n, bool eos, AdpcmState &st) {
  if (n < 0 || n > 2000) return -1;
  int payload = (n + 1) >> 1;
  int total = ADPCM_HDR + payload;
  if (!dst || cap < total) return -1;
  dst[0] = 'S'; dst[1] = 'A'; dst[2] = 1; dst[3] = eos ? 1 : 0;
  dst[4] = (uint8_t)(seq & 255); dst[5] = (uint8_t)((seq >> 8) & 255);
  dst[6] = (uint8_t)(st.pred & 255); dst[7] = (uint8_t)((st.pred >> 8) & 255);
  dst[8] = (uint8_t)st.idx; dst[9] = 0;
  dst[10] = (uint8_t)(n & 255); dst[11] = (uint8_t)((n >> 8) & 255);
  dst[12] = (uint8_t)(payload & 255); dst[13] = (uint8_t)((payload >> 8) & 255);
  dst[14] = 0; dst[15] = 0;
  if (n > 0) adpcmEncode(st, pcm, n, dst + ADPCM_HDR);
  return total;
}

// Returns sample count, or -1. *eos set when the flag is present.
inline int adpcmUnpackFrame(const uint8_t *frm, int len, int16_t *pcm, int cap, bool *eos) {
  if (!frm || len < ADPCM_HDR || frm[0] != 'S' || frm[1] != 'A' || frm[2] != 1) return -1;
  int n = frm[10] | (frm[11] << 8);
  int payload = frm[12] | (frm[13] << 8);
  if (n < 0 || n > 2000 || payload != ((n + 1) >> 1) || len < ADPCM_HDR + payload) return -1;
  if (pcm && n > cap) return -1;
  if (eos) *eos = (frm[3] & 1) != 0;
  AdpcmState st;
  st.pred = (int16_t)(frm[6] | (frm[7] << 8));
  st.idx = frm[8];
  if (st.idx < 0 || st.idx > 88) return -1;
  if (n > 0 && pcm) adpcmDecode(st, frm + ADPCM_HDR, n, pcm);
  return n;
}
