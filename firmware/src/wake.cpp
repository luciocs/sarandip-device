// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 The Sarandip Casa authors
#include "wake.h"
#include <frontend.h>
#include <frontend_util.h>
#include <tensorflow/lite/micro/micro_interpreter.h>
#include <tensorflow/lite/micro/micro_mutable_op_resolver.h>
#include <tensorflow/lite/micro/micro_resource_variable.h>
#include <tensorflow/lite/micro/micro_allocator.h>
#include <tensorflow/lite/schema/schema_generated.h>
#include <esp_heap_caps.h>

static const int FEAT = 40, MIN_SLICES = 100, VAR_ARENA = 1024;
static FrontendConfig fcfg; static FrontendState fst; static bool feOk = false;
static tflite::MicroMutableOpResolver<20> res; static bool resOk = false;
static uint8_t peak = 0;
struct Slot {                                   // one per loaded model (was file-static state in v0.2)
  uint8_t *arena = nullptr, *varArena = nullptr; size_t arenaSz = 0;
  tflite::MicroInterpreter *interp = nullptr;
  uint8_t probs[32]; int win = 10, lastIdx = 0, stride = 1, strideStep = 0;
  int16_t ignoreWin = -MIN_SLICES; uint8_t cutoffU8 = 168;
  // v0.4.2 calibration stats (RAM only, no audio)
  uint8_t hist[32]; uint8_t hIdx = 0;
  bool epOn = false; uint8_t epMax = 0, epA10 = 0, epA12 = 0, epA16 = 0, epA20 = 0, epAW = 0;
  int16_t minHiS = -1;   // v0.4.11: per-model wake_min_hi (-1 = global)
  uint16_t epHi = 0, epLen = 0, epQuiet = 0; uint32_t epMs = 0, detN = 0, nearN = 0; bool epBlk = false;
};
static Slot slots[WAKE_MAX];
uint8_t wakePeak() { uint8_t p = peak; peak = 0; return p; }

static const uint8_t EP_START = 102, EP_QUIET = 51, EP_NEAR = 128; static const uint16_t EP_END_N = 30;
static WakeEp epRing[32]; static uint32_t epSeq = 0;
static uint8_t cutAdd = 0; static uint16_t minHi = 0;   // v0.4.4: barge-in boost / min-hi gate
static uint8_t cntThr = 0; static uint16_t cntN = 0; static uint32_t infSeq = 0, pbN = 0; static uint8_t trRing[1024]; static bool invoked = false;   // v0.4.7
void wakeCountStart(uint8_t t) { cntThr = t; cntN = 0; }
uint16_t wakeCountGet() { return cntN; }
uint32_t wakeInferSeq() { return infSeq; }
uint32_t wakePbSeq() { return pbN; }
int wakeTrace(uint8_t *out, int n) { n = min<int>(n, min<uint32_t>(1024, pbN)); for (int k = 0; k < n; k++) out[k] = trRing[(pbN - n + k) & 1023]; return n; }
static volatile bool pbMode = false; static volatile uint32_t blockedHi = 0;   // v0.4.5
void wakeSetPlayback(bool on) { pbMode = on; }
uint32_t wakeBlockedHi() { return blockedHi; }
void wakeSetBoost(float add) { cutAdd = (uint8_t)constrain((int)lroundf(add * 255.f), 0, 60); }
void wakeSetMinHi(int n) { minHi = (uint16_t)constrain(n, 0, 32); }
void wakeSetMinHiSlot(int i, int n) { if (i >= 0 && i < WAKE_MAX) slots[i].minHiS = n < 0 ? -1 : (int16_t)constrain(n, 0, 32); }
int wakeMinHiOf(int i) { return (i < 0 || i >= WAKE_MAX) ? 0 : slots[i].minHiS >= 0 ? slots[i].minHiS : minHi; }
uint32_t wakeEpSeq() { return epSeq; }
bool wakeEpGet(uint32_t q, WakeEp &o) { if (!q || q > epSeq || epSeq - q >= 32) return false; o = epRing[q & 31]; return o.seq == q; }
void wakeSlotStats(int i, uint32_t &d, uint32_t &n, uint8_t &w, uint8_t &c) {
  d = n = 0; w = c = 0; if (i < 0 || i >= WAKE_MAX) return; d = slots[i].detN; n = slots[i].nearN; w = slots[i].win; c = slots[i].cutoffU8; }
static uint8_t histAvg(const Slot &s, int n) { uint32_t a = 0; for (int k = 0; k < n; k++) a += s.hist[(s.hIdx - k) & 31]; return a / n; }
uint8_t wakeShortAvg(int n) {   // v0.4.6: max over loaded models of the average of the last n inferences (barge-in duck trigger)
  uint8_t m = 0; n = constrain(n, 1, 32); for (auto &s : slots) if (s.interp) m = max(m, histAvg(s, n)); return m; }
static void epEnd(Slot &s, int idx, bool det) {
  if (!s.epOn) { if (det) s.detN++; return; } s.epOn = false;
  if (det) s.detN++; else if (s.epMax >= EP_NEAR) s.nearN++; else return;
  WakeEp &e = epRing[++epSeq & 31];
  e = {epSeq, s.epMs, (int8_t)idx, det, s.epMax, s.epA10, s.epA12, s.epA16, s.epA20, s.epAW, (uint8_t)s.win, (uint8_t)min(255, s.cutoffU8 + cutAdd), s.epHi, s.epLen, (uint8_t)(pbMode ? 1 : 0), (uint8_t)(s.epBlk ? 1 : 0)};
  Serial.printf("[wake] %s slot %d: max %.2f avg10 %.2f avg16 %.2f avg20 %.2f avgW%d %.2f (cut %.2f) hi %u len %u\n", det ? "DET" : "near-miss",
                idx, s.epMax / 255.f, s.epA10 / 255.f, s.epA16 / 255.f, s.epA20 / 255.f, s.win, s.epAW / 255.f, s.cutoffU8 / 255.f, s.epHi, s.epLen);
}
static void epUpdate(Slot &s, int idx, uint8_t p) {
  s.hIdx = (s.hIdx + 1) & 31; s.hist[s.hIdx] = p;
  if (!s.epOn) { if (p < EP_START) return;
    s.epOn = true; s.epMax = s.epA10 = s.epA12 = s.epA16 = s.epA20 = s.epAW = 0; s.epHi = s.epLen = s.epQuiet = 0; s.epMs = millis(); s.epBlk = false; }
  s.epMax = max(s.epMax, p); s.epA10 = max(s.epA10, histAvg(s, 10)); s.epA12 = max(s.epA12, histAvg(s, 12));
  s.epA16 = max(s.epA16, histAvg(s, 16)); s.epA20 = max(s.epA20, histAvg(s, 20)); s.epAW = max(s.epAW, histAvg(s, s.win));
  if (p >= s.cutoffU8) s.epHi++;
  if (s.epLen < 65535) s.epLen++;
  if (p < EP_QUIET) { if (++s.epQuiet >= EP_END_N) epEnd(s, idx, false); } else s.epQuiet = 0;
}

static void regOps() { /* unchanged from v0.2 */
  if (resOk) return;
  res.AddCallOnce(); res.AddVarHandle(); res.AddReshape(); res.AddReadVariable(); res.AddStridedSlice();
  res.AddConcatenation(); res.AddAssignVariable(); res.AddConv2D(); res.AddMul(); res.AddAdd(); res.AddMean();
  res.AddFullyConnected(); res.AddLogistic(); res.AddQuantize(); res.AddDepthwiseConv2D(); res.AddAveragePool2D();
  res.AddMaxPool2D(); res.AddPad(); res.AddPack(); res.AddSplitV();
  resOk = true;
}
static void feBegin() { /* unchanged from v0.2 */
  if (feOk) return;
  fcfg.window.size_ms = 30; fcfg.window.step_size_ms = 10;
  fcfg.filterbank.num_channels = FEAT; fcfg.filterbank.lower_band_limit = 125.0; fcfg.filterbank.upper_band_limit = 7500.0;
  fcfg.noise_reduction.smoothing_bits = 10; fcfg.noise_reduction.even_smoothing = 0.025; fcfg.noise_reduction.odd_smoothing = 0.06;
  fcfg.noise_reduction.min_signal_remaining = 0.05;
  fcfg.pcan_gain_control.enable_pcan = 1; fcfg.pcan_gain_control.strength = 0.95; fcfg.pcan_gain_control.offset = 80.0;
  fcfg.pcan_gain_control.gain_bits = 21; fcfg.log_scale.enable_log = 1; fcfg.log_scale.scale_shift = 6;
  feOk = FrontendPopulateState(&fcfg, &fst, 16000);
}
static uint8_t *allocArena(size_t n) {
  uint8_t *p = (uint8_t *)heap_caps_aligned_alloc(16, n, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!p) p = (uint8_t *)heap_caps_aligned_alloc(16, n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return p;
}
void wakeSetCutoff(int i, float c, int w) {
  if (i < 0 || i >= WAKE_MAX) return; Slot &s = slots[i];
  s.cutoffU8 = (uint8_t)constrain((int)lroundf(c * 255.f), 1, 255);
  s.win = constrain(w, 1, 32); memset(s.probs, 0, sizeof(s.probs)); s.lastIdx = 0;
}
void wakeUnload(int i) {
  if (i < 0 || i >= WAKE_MAX) return; Slot &s = slots[i];
  if (s.interp) { delete s.interp; s.interp = nullptr; }
  if (s.arena) { heap_caps_free(s.arena); s.arena = nullptr; } s.arenaSz = 0;
}
bool wakeBegin(int i, const uint8_t *model, size_t arenaHint, float cutoff, int window) {
  if (i < 0 || i >= WAKE_MAX) return false;
  feBegin(); regOps();
  if (!feOk) { Serial.println("[wake] frontend init failed"); return false; }
  wakeUnload(i); Slot &s = slots[i];
  if (!s.varArena) s.varArena = allocArena(VAR_ARENA);   // resource variables are per interpreter
  const tflite::Model *m = tflite::GetModel(model);
  if (m->version() != TFLITE_SCHEMA_VERSION) { Serial.println("[wake] bad model schema"); return false; }
  size_t tries[] = {(arenaHint + 15) & ~15u, (arenaHint * 3 / 2 + 15) & ~15u, (arenaHint * 2 + 15) & ~15u};
  for (size_t sz : tries) {
    s.arena = allocArena(sz); if (!s.arena) continue;
    auto *ma = tflite::MicroAllocator::Create(s.varArena, VAR_ARENA);
    auto *mrv = tflite::MicroResourceVariables::Create(ma, 20);
    s.interp = new tflite::MicroInterpreter(m, res, s.arena, sz, mrv);
    if (s.interp->AllocateTensors() == kTfLiteOk) { s.arenaSz = sz; break; }
    delete s.interp; s.interp = nullptr; heap_caps_free(s.arena); s.arena = nullptr;
  }
  if (!s.interp) { Serial.printf("[wake] slot %d AllocateTensors failed\n", i); return false; }
  TfLiteTensor *in = s.interp->input(0), *out = s.interp->output(0);
  if (in->dims->size != 3 || in->dims->data[2] != FEAT || in->type != kTfLiteInt8 || out->type != kTfLiteUInt8) {
    Serial.println("[wake] unexpected model tensors"); wakeUnload(i); return false;
  }
  s.stride = in->dims->data[1]; s.strideStep = 0;
  wakeSetCutoff(i, cutoff, window); wakeReset();
  Serial.printf("[wake] slot %d ok: stride %d, arena %u (used %u), cutoff %u/255, window %d\n",
                i, s.stride, s.arenaSz, s.interp->arena_used_bytes(), s.cutoffU8, s.win);
  return true;
}
bool wakeReady() { return wakeCount() > 0; }
bool wakeSlotReady(int i) { return i >= 0 && i < WAKE_MAX && slots[i].interp != nullptr; }
int wakeCount() { int n = 0; for (auto &s : slots) n += s.interp != nullptr; return n; }
size_t wakeArenaSize() { size_t n = 0; for (auto &s : slots) n += s.arenaSz; return n; }
void wakeReset() {
  for (int i = 0; i < WAKE_MAX; i++) { Slot &s = slots[i]; epEnd(s, i, false);
    memset(s.probs, 0, sizeof(s.probs)); memset(s.hist, 0, sizeof(s.hist)); s.ignoreWin = -MIN_SLICES; }
  if (feOk) FrontendReset(&fst);
}
static void infer(Slot &s, int idx, const int8_t *f, WakeEvent &ev) {  // same math as v0.2, per slot
  TfLiteTensor *in = s.interp->input(0);
  s.strideStep %= s.stride;
  memcpy(in->data.int8 + FEAT * s.strideStep, f, FEAT);
  if (++s.strideStep >= s.stride) {
    if (s.interp->Invoke() != kTfLiteOk) return;
    if (++s.lastIdx >= s.win) s.lastIdx = 0;
    s.probs[s.lastIdx] = s.interp->output(0)->data.uint8[0];
    if (s.probs[s.lastIdx] > peak) peak = s.probs[s.lastIdx];
    epUpdate(s, idx, s.probs[s.lastIdx]);   // v0.4.2 calibration stats
    invoked = true;
  }
  uint32_t cu = min<uint32_t>(255, (uint32_t)s.cutoffU8 + cutAdd);   // v0.4.4: + barge-in boost while speaking
  if (s.probs[s.lastIdx] < cu) s.ignoreWin = min<int16_t>(s.ignoreWin + 1, 0);
  if (s.ignoreWin < 0 || ev.detected) return;
  uint32_t sum = 0; uint8_t mx = 0;
  for (int i = 0; i < s.win; i++) { sum += s.probs[i]; mx = max(mx, s.probs[i]); }
  if (sum > cu * s.win) {
    uint16_t mh = s.minHiS >= 0 ? (uint16_t)s.minHiS : minHi;   // v0.4.11 per model
    if (mh && !pbMode && (!s.epOn || s.epHi < mh)) { if (s.epOn && !s.epBlk) { s.epBlk = true; blockedHi++; } return; }   // wake_min_hi gate (0 = off; not during playback)
    ev.detected = true; ev.avg = sum / s.win; ev.max = mx; ev.idx = idx;
    ev.hi = s.epHi; ev.cut = (uint8_t)min<uint32_t>(255, (uint32_t)s.cutoffU8 + cutAdd); epEnd(s, idx, true); }
}
WakeEvent wakeFeed(const int16_t *s, size_t n) {
  WakeEvent ev = {false, 0, 0, -1};
  if (!wakeReady() || !feOk) return ev;
  while (n > 0) {
    size_t used = 0;
    FrontendOutput o = FrontendProcessSamples(&fst, s, n, &used);   // features computed ONCE for all models
    s += used; n -= used;
    if (o.size == FEAT) {
      int8_t f[FEAT];
      for (int i = 0; i < FEAT; i++) {
        int32_t v = ((int32_t)o.values[i] * 256 + 333) / 666 - 128;
        f[i] = (int8_t)constrain(v, -128, 127);
      }
      invoked = false;
      for (int i = 0; i < WAKE_MAX; i++) if (slots[i].interp) infer(slots[i], i, f, ev);
      if (invoked) {   // v0.4.7: per-frame max score -> confirm counter + playback trace (numbers only)
        uint8_t mx = 0; for (auto &q : slots) if (q.interp) mx = max(mx, q.probs[q.lastIdx]);
        if (pbMode) trRing[pbN++ & 1023] = mx; infSeq++;
        if (cntThr && mx >= cntThr && cntN < 65535) cntN++; }
      if (ev.detected) { wakeReset(); return ev; }
    }
    if (used == 0) break;
  }
  return ev;
}
