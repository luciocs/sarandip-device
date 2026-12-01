// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 The Sarandip Casa authors
// Host test for late_reply.h (protocol sarandip-ws-1): frame parser, reconnect policy,
// late-reply state machine and waiting LED.
//   tools/run_host_tests.sh
#include "late_reply.h"
#include <stdio.h>

static int g_fail = 0;
static void expect(bool c, const char *m) { if (!c) { fprintf(stderr, "FAIL %s\n", m); g_fail++; } }

static void frames() {
  WsHdr h;
  const uint8_t txt[] = {0x81, 0x05};
  expect(wsParseHeader(txt, 2, h) == 2 && h.op == 1 && h.fin && !h.masked && h.len == 5, "short text");
  expect(wsParseHeader(txt, 1, h) == WS_HDR_NEED_MORE, "1 byte: need more");
  const uint8_t bin8k[] = {0x82, 126, 0x20, 0x00};
  expect(wsHeaderNeed(bin8k[1]) == 4, "16-bit length: 4 bytes");
  expect(wsParseHeader(bin8k, 3, h) == WS_HDR_NEED_MORE, "16-bit length incomplete");
  expect(wsParseHeader(bin8k, 4, h) == 4 && h.op == 2 && h.len == 8192, "binary 8192 B (server frame)");
  const uint8_t big[] = {0x82, 127, 0, 0, 0, 0, 0, 1, 0, 0};
  expect(wsParseHeader(big, 10, h) == 10 && h.len == 65536, "64-bit length");
  const uint8_t bigBad[] = {0x82, 127, 0x80, 0, 0, 0, 0, 0, 0, 0};
  expect(wsParseHeader(bigBad, 10, h) == WS_HDR_ERROR, "64-bit length with MSB: error");
  const uint8_t masked[] = {0x81, 0x83, 1, 2, 3, 4};
  expect(wsHeaderNeed(masked[1]) == 6 && wsParseHeader(masked, 6, h) == 6 && h.masked && h.mask[3] == 4 && h.len == 3, "masked");
  const uint8_t rsv[] = {0xC1, 0x01};
  expect(wsParseHeader(rsv, 2, h) == WS_HDR_ERROR, "RSV1 without extension: error");
  const uint8_t op3[] = {0x83, 0x00};
  expect(wsParseHeader(op3, 2, h) == WS_HDR_ERROR, "reserved opcode: error");
  const uint8_t pingBig[] = {0x89, 126, 0, 200};
  expect(wsParseHeader(pingBig, 4, h) == WS_HDR_ERROR, "ping > 125: error");
  const uint8_t pingFrag[] = {0x09, 0x00};
  expect(wsParseHeader(pingFrag, 2, h) == WS_HDR_ERROR, "fragmented control: error");
  const uint8_t pong[] = {0x8A, 0x00};
  expect(wsParseHeader(pong, 2, h) == 2 && h.op == 10, "empty pong");
  const uint8_t close[] = {0x88, 0x02};
  expect(wsParseHeader(close, 2, h) == 2 && h.op == 8 && h.len == 2, "close with code");
  const uint8_t cont[] = {0x00, 0x10};
  expect(wsParseHeader(cont, 2, h) == 2 && h.op == 0 && !h.fin, "continuation");
}

static void backoff() {
  expect(wsLongBackoff(401, 0) && wsLongBackoff(403, 0), "401/403 on upgrade: 5 min");
  expect(wsLongBackoff(0, 4401) && wsLongBackoff(0, 4403) && wsLongBackoff(0, 4400), "4400/4401/4403: 5 min");
  expect(!wsLongBackoff(101, 4000), "4000 replaced: normal backoff");
  expect(!wsLongBackoff(101, 1006) && !wsLongBackoff(0, 0) && !wsLongBackoff(500, 0) && !wsLongBackoff(101, 1000), "common drop: normal backoff");
  expect(WS_LONG_BACKOFF_MS == 300000, "long wait = 5 min");
}

static void lateReply() {
  LateReply r; lrInit(r);
  // accepted while idle, plays, ends
  expect(lrOnStart(r, false, true, true, 1, "t_0123456789abcdef", 1000) == LR_ACCEPT && r.state == LR_RECEIVING, "idle: accepted");
  expect(strcmp(r.turnId, "t_0123456789abcdef") == 0, "keeps turn_id");
  expect(!lrClaimTurn(r), "a turn cannot start while a late reply plays");
  expect(lrOnBinary(r, 8192, 1100) && lrOnBinary(r, 8192, 1200) && lrOnBinary(r, 1000, 1300), "binaries accepted");
  expect(r.bytesIn == 17384 && r.frames == 3 && r.framesOdd == 0 && r.framesBig == 0, "counters");
  lrOnSpeakerOn(r);
  expect(r.state == LR_PLAYING, "speaker on");
  expect(!lrDone(r, true, 1400), "no tts_end: not finished");
  lrOnEnd(r, 1400);
  expect(!lrDone(r, false, 1500), "ring has audio: not finished");
  expect(lrDone(r, true, 1500), "tts_end + empty ring: finished");
  lrFinish(r);
  expect(r.state == LR_IDLE && r.played == 1 && lrClaimTurn(r), "back to idle; a turn can claim");
  // turn claimed: dropped
  expect(lrOnStart(r, false, true, true, 2, "t_a", 2000) == LR_DROP_TURN && r.dropping, "turn claimed: dropped");
  expect(!lrOnBinary(r, 8192, 2001), "binary of a dropped stream is not taken");
  lrOnEnd(r, 2002);
  expect(!r.dropping, "tts_end ends the drop");
  lrReleaseTurn(r);
  expect(lrOnStart(r, false, false, true, 3, "t_b", 2100) == LR_DROP_TURN, "not idle: dropped");
  lrOnEnd(r, 2101);
  // muted
  expect(lrOnStart(r, true, true, true, 4, "t_c", 3000) == LR_DROP_MUTED && r.dropMuted == 1, "muted: dropped");
  expect(!lrOnBinary(r, 8192, 3001), "muted: binary dropped");
  lrOnEnd(r, 3002);
  // format
  expect(!lrFormatOk("mp3", 16000) && !lrFormatOk("pcm_s16le", 24000) && lrFormatOk("pcm_s16le", 16000) && lrFormatOk("", 0), "format");
  expect(lrOnStart(r, false, true, false, 5, "t_d", 3100) == LR_DROP_FORMAT, "wrong format: dropped");
  lrOnEnd(r, 3101);
  // queue: 2nd tts_start while the 1st plays
  expect(lrOnStart(r, false, true, true, 6, "t_e", 4000) == LR_ACCEPT, "accepts the 1st");
  lrOnSpeakerOn(r);
  expect(lrOnStart(r, false, false, true, 7, "t_f", 4100) == LR_QUEUE && r.openStreams == 2 && r.queued == 1, "2nd is queued");
  expect(lrOnBinary(r, 8192, 4200), "2nd binary goes to the same ring");
  lrOnEnd(r, 4300);
  expect(!lrDone(r, true, 4300), "missing the 2nd tts_end");
  lrOnEnd(r, 4400);
  expect(lrDone(r, true, 4400), "two tts_end: finished");
  lrFinish(r);
  // queue while muted: mute wins
  expect(lrOnStart(r, false, true, true, 8, "t_g", 5000) == LR_ACCEPT, "accepted");
  expect(lrOnStart(r, true, false, true, 9, "t_h", 5100) == LR_DROP_MUTED, "queue while muted: dropped");
  lrOnEnd(r, 5101);
  // stopped midway (button or mute): drop the rest until tts_end
  lrOnSpeakerOn(r);
  lrStop(r);
  expect(r.state == LR_IDLE && r.dropping && r.stopped == 1, "stopped: idle and dropping");
  expect(!lrOnBinary(r, 8192, 5200), "rest dropped");
  lrOnEnd(r, 5300);
  expect(!r.dropping, "tts_end closes");
  // WS dropped midway: play what is there and end on an empty ring
  expect(lrOnStart(r, false, true, true, 10, "t_i", 6000) == LR_ACCEPT, "accepted");
  lrOnBinary(r, 8192, 6100);
  lrOnSpeakerOn(r);
  lrOnWsDown(r);
  expect(lrDone(r, true, 6200), "WS down: ends when the ring drains");
  lrFinish(r);
  // dead stream without tts_end: 8 s of nothing
  expect(lrOnStart(r, false, true, true, 11, "t_j", 7000) == LR_ACCEPT, "accepted");
  lrOnSpeakerOn(r);
  expect(!lrDone(r, true, 7000 + LR_STALE_MS - 1), "before 8 s: waits");
  expect(lrDone(r, true, 7000 + LR_STALE_MS), "8 s of nothing: ends");
  lrFinish(r);
  // binary outside a stream
  expect(!lrOnBinary(r, 8192, 9000), "binary without tts_start: dropped");
  // odd / big frames are counted
  expect(lrOnStart(r, false, true, true, 12, nullptr, 9100) == LR_ACCEPT && r.turnId[0] == 0, "turn_id missing");
  lrOnBinary(r, 8191, 9101); lrOnBinary(r, 9000, 9102);
  expect(r.framesOdd == 1 && r.framesBig == 1, "odd and big frames counted");
}

static void lateWait() {
  LateWait w = {};
  lwArm(w, "t_0123456789abcdef", 1000);
  expect(lwActive(w, 1000) && lwActive(w, 1000 + LATE_WAIT_MS - 1), "waiting LED up to 120 s");
  expect(!lwActive(w, 1000 + LATE_WAIT_MS), "expires at 120 s");
  lwArm(w, "t_aaaa", 0xFFFFFF00u);   // atravessa o wrap do millis()
  expect(lwActive(w, 0x00000100u), "millis wrap-around");
  lwOnStart(w, "t_bbbb");
  expect(lwActive(w, 0x00000200u), "another turn does not clear");
  lwOnStart(w, "t_aaaa");
  expect(!lwActive(w, 0x00000300u), "expected turn clears");
  lwArm(w, "", 0);
  lwOnStart(w, "t_x");
  expect(!lwActive(w, 1), "no turn_id: any tts_start clears");
  lwArm(w, "t_y", 0); lwCancel(w);
  expect(!lwActive(w, 1), "mute cancels");
  expect(lateReplyHeaderOn("1") && lateReplyHeaderOn(" 1") && !lateReplyHeaderOn("0") && !lateReplyHeaderOn("") && !lateReplyHeaderOn(nullptr) && !lateReplyHeaderOn("10"), "Late-Reply header");
  char id[24];
  lrSafeId(id, sizeof id, "t_0123456789abcdef"); expect(strcmp(id, "t_0123456789abcdef") == 0, "safe turn_id");
  lrSafeId(id, sizeof id, "t_\"x"); expect(id[0] == 0, "quotes: empty");
  lrSafeId(id, sizeof id, "t_0123456789abcdef0123456789"); expect(id[0] == 0, "too long: empty");
}

int main() {
  frames();
  backoff();
  lateReply();
  lateWait();
  if (g_fail) { fprintf(stderr, "%d failed\n", g_fail); return 1; }
  printf("ok\n");
  return 0;
}
