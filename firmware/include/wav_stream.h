// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 The Sarandip Casa authors
#pragma once
// How many PCM bytes the player reads after the WAV header.
// dataLen 0 or 0xFFFFFFFF = open-ended body. A known Content-Length cuts at the end.
// Without Content-Length the end is the connection closing. Transfer-Encoding: chunked
// is not required (the player also understands it).
#include <stdint.h>

inline uint32_t wavPcmBytes(uint32_t dataLen, long contentLen, uint32_t hdrBytes) {
  uint32_t left = (dataLen == 0u || dataLen == 0xFFFFFFFFu) ? 0xFFFFFFFFu : dataLen;
  if (left == 0xFFFFFFFFu && contentLen > (long)hdrBytes)
    left = (uint32_t)contentLen - hdrBytes;
  return left;
}

inline bool wavStreamOpenEnded(uint32_t dataLen, long contentLen, uint32_t hdrBytes) {
  return wavPcmBytes(dataLen, contentLen, hdrBytes) == 0xFFFFFFFFu;
}

// The contract does not depend on chunked encoding. PCM16 phrases arrive in order in the same data chunk.
inline bool wavStreamRequiresChunked() { return false; }
