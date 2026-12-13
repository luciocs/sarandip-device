// SPDX-License-Identifier: Apache-2.0
// Touch panel task. See include/touch_panel.h and docs/touch-panel.md. Compiles to nothing without -DSARANDIP_TOUCH_PANEL.
#include "touch_panel.h"
#ifdef SARANDIP_TOUCH_PANEL
#include <Arduino.h>
#include <math.h>
#include "driver/touch_sensor_legacy.h"
#include "face_display.h"

volatile bool touchPanelBtn = false;
volatile bool touchSoftMute = false;
volatile bool touchPanelBeepReq = false;
volatile uint32_t touchFbUntil = 0;
volatile uint8_t touchFbKind = 0, touchFbLevel = 0;

#define HIST 4
#define MS2N(ms) ((ms) * TOUCH_PANEL_HZ / 1000 > 0 ? (ms) * TOUCH_PANEL_HZ / 1000 : 1)   // ms -> samples (>= 1)

enum TouchSt { TS_IDLE, TS_PRESS, TS_SETTLE };
struct Pad {
  touch_pad_t ch; const char *name; float enter;
  bool ok = true; int warm = 0; uint32_t acc = 0;
  float baseline = 0, peak = 0, trough = 0, delta = 0, hist[HIST] = {}; int histN = 0, sign = 1;
  int above = 0, relN = 0, repN = 0, setN = 0;
  bool touched = false, evPress = false, evRelease = false; TouchSt st = TS_IDLE; uint32_t raw = 0, pressMs = 0;
  // slider-swipe bookkeeping (does not feed back into the glove state machine above)
  int runN = 0;                    // consecutive samples of contact (>= enter above baseline, or a confirmed press); 0 = none
  bool qual = false, qHave = false;   // qual: current contact >= TOUCH_PANEL_SWIPE_SUSTAIN_MS; qHave: a qualified contact happened since the gesture engine last reset
  uint32_t qStart = 0, lastAct = 0; float qPeak = 0;   // qStart: time the qualified contact began (back-dated); lastAct: last sample with any contact; qPeak: peak |delta| of it
};

// One 20 Hz step of the glove state machine (touch_test.cpp), per pad. Sets evPress / evRelease for one sample.
static void padStep(Pad &p, uint32_t now) {
  p.evPress = p.evRelease = false;
  if (!p.ok) return;
  uint32_t raw = 0;
  if (touch_pad_read_raw_data(p.ch, &raw) != ESP_OK) { p.ok = false; Serial.printf("[touch] %s: read failed, pad disabled\n", p.name); return; }
  p.raw = raw;
  if (p.warm < TOUCH_PANEL_WARMUP) {
    p.acc += raw; p.warm++; p.baseline = (float)p.acc / (float)p.warm; p.delta = 0; p.touched = false;
    if (p.warm == TOUCH_PANEL_WARMUP) Serial.printf("[touch] %s baseline ready %.0f (enter +%.1f%%)\n", p.name, (double)p.baseline, (double)p.enter);
    return;
  }
  if (p.baseline < 1.0f) p.baseline = 1.0f;
  float delta = 100.0f * ((float)raw - p.baseline) / p.baseline, ad = fabsf(delta);
  int lag = MS2N(TOUCH_PANEL_SLOPE_MS);
  float d100 = (p.histN > lag && lag <= HIST) ? p.hist[lag - 1] : delta;
  float mag = delta * (float)p.sign;
  if (p.st == TS_IDLE) {
    if (ad >= p.enter) {
      if (++p.above >= MS2N(TOUCH_PANEL_SUSTAIN_MS)) {
        p.sign = delta >= 0 ? 1 : -1; p.peak = ad; p.trough = ad; p.touched = true; p.st = TS_PRESS; p.pressMs = now;
        p.above = p.relN = p.repN = p.setN = 0; p.evPress = true;
      }
    } else p.above = 0;
    if (!p.touched && ad <= TOUCH_PANEL_SETTLE_PCT) p.baseline += TOUCH_PANEL_BASELINE_ALPHA * ((float)raw - p.baseline);   // drift tracking
  } else if (p.st == TS_PRESS) {
    if (mag > p.peak) p.peak = mag;
    float drop = (d100 - delta) * (float)p.sign;
    bool byPeak = p.peak > 0.0f && mag <= p.peak * TOUCH_PANEL_PEAK_RELEASE;
    bool bySlope = p.histN > lag && drop >= TOUCH_PANEL_SLOPE_PTS;
    if (byPeak || bySlope) {
      if (++p.relN >= MS2N(TOUCH_PANEL_RELEASE_CONFIRM_MS)) { p.touched = false; p.st = TS_SETTLE; p.trough = mag; p.relN = p.repN = p.setN = 0; p.evRelease = true; }
    } else p.relN = 0;
    if (p.st == TS_PRESS && now - p.pressMs > (uint32_t)(TOUCH_PANEL_STUCK_MS > TOUCH_PANEL_LONG_MS + TOUCH_PANEL_STUCK_MARGIN_MS ? TOUCH_PANEL_STUCK_MS : TOUCH_PANEL_LONG_MS + TOUCH_PANEL_STUCK_MARGIN_MS)) {   // stuck "press": adopt the current level as the new baseline
      Serial.printf("[touch] %s stuck %lu ms -> re-baseline %u\n", p.name, (unsigned long)(now - p.pressMs), (unsigned)raw);
      p.baseline = (float)raw; p.touched = false; p.st = TS_IDLE; p.above = p.setN = 0; p.peak = 0; p.evRelease = true;
    }
  } else {   // TS_SETTLE: released, tail still decaying; baseline frozen
    if (mag < p.trough) p.trough = mag;
    if (ad <= TOUCH_PANEL_SETTLE_PCT) { if (++p.setN >= MS2N(TOUCH_PANEL_SETTLE_MS)) { p.st = TS_IDLE; p.setN = p.repN = p.above = 0; p.peak = 0; } }
    else p.setN = 0;
    if (mag - p.trough >= p.enter) {
      if (++p.repN >= MS2N(TOUCH_PANEL_REPRESS_SUSTAIN_MS)) {
        p.sign = delta >= 0 ? 1 : -1; p.peak = ad; p.trough = ad; p.touched = true; p.st = TS_PRESS; p.pressMs = now;
        p.above = p.relN = p.repN = p.setN = 0; p.evPress = true;
      }
    } else p.repN = 0;
  }
  for (int i = HIST - 1; i > 0; --i) p.hist[i] = p.hist[i - 1];
  p.hist[0] = delta; if (p.histN < HIST) p.histN++;
  p.delta = delta;
  // contact run for the swipe decision: candidate samples in IDLE (above), rising samples in SETTLE (repN), the whole press otherwise
  int cand = p.touched ? p.runN + 1 : (p.st == TS_IDLE ? p.above : (p.st == TS_SETTLE ? p.repN : 0));
  bool wasQ = p.qual;
  p.runN = cand;
  if (cand > 0) { p.lastAct = now; if (cand == 1 || ad > p.qPeak) p.qPeak = ad; }
  p.qual = cand >= MS2N(TOUCH_PANEL_SWIPE_SUSTAIN_MS);
  if (p.qual && !wasQ) { p.qHave = true; p.qStart = now - (uint32_t)((cand - 1) * 1000 / TOUCH_PANEL_HZ); }
}

#if TOUCH_PANEL_DEBUG
#define TDBG(...) Serial.printf(__VA_ARGS__)
#else
#define TDBG(...) ((void)0)
#endif
static int g_pinMute = -1;
static bool hwMuteClosed() { return g_pinMute >= 0 && digitalRead(g_pinMute) == LOW; }
static void fb(uint8_t kind, uint8_t level, uint32_t now) { touchFbLevel = level; touchFbKind = kind; touchFbUntil = now + TOUCH_PANEL_FB_MS; }

// ---- volume: existing firmware volume (0..100, 80 = unity), local change + debounced NVS commit ----
static bool volPending = false; static uint32_t volLastMs = 0;
static void volStep(int d, uint32_t now, const char *why) {
  int cur = touchVolumeGet(), v = cur + d;
  if (v < TOUCH_PANEL_VOL_MIN) v = TOUCH_PANEL_VOL_MIN;
  if (v > 100) v = 100;
  if (v != cur) { touchVolumeSet(v); volPending = true; volLastMs = now; Serial.printf("[touch] volume %d -> %d (%s)\n", cur, v, why); }
  fb(1, (uint8_t)v, now);
  displayVolume(v);
}
// hold progress on the mic pad: ring bar + display arc filling 0 -> 100 (kind 3); refreshed every sample, cleared on release
static void holdFb(int pct, uint32_t now) { touchFbLevel = (uint8_t)pct; touchFbKind = 3; touchFbUntil = now + 250; }
static void holdFbClear() { if (touchFbKind == 3) { touchFbUntil = 0; touchFbKind = 0; } displayVolume(-1); }
static void toggleMute(uint32_t now) {
  if (hwMuteClosed()) { Serial.println("[touch] mute toggle refused: the GPIO9 switch is closed (switch wins)"); fb(2, 0, now); return; }
  touchSoftMute = !touchSoftMute;
  Serial.printf("[touch] mic %s by touch\n", touchSoftMute ? "MUTED" : "UNMUTED");
}
static void talk(uint32_t now) {
  if (hwMuteClosed() || touchSoftMute) { Serial.println("[touch] talk ignored: muted"); fb(2, 0, now); return; }
  Serial.println("[touch] mic pad tap -> listen / barge-in");
  touchPanelBtn = true;
  touchPanelTalk();
}

static void touchTask(void *) {
  Pad mic{TOUCH_PAD_NUM14, "mic(14)", TOUCH_PANEL_ENTER_PCT_MIC}, minus{TOUCH_PAD_NUM1, "vol-(1)", TOUCH_PANEL_ENTER_PCT_MINUS}, plus{TOUCH_PAD_NUM2, "vol+(2)", TOUCH_PANEL_ENTER_PCT_PLUS};
  enum { SL_IDLE, SL_PEND, SL_REPEAT, SL_SWALLOW } sl = SL_IDLE; uint32_t slT0 = 0, slNext = 0; Pad *rp = &plus; bool mPress = false, pPress = false;
  uint32_t micDown = 0, btnUntil = 0, dbgAt = 0; bool micLong = false, micProg = false;
  vTaskDelay(pdMS_TO_TICKS(80));
  for (;;) {
    uint32_t now = millis();
    padStep(mic, now); padStep(minus, now); padStep(plus, now);

    // ---- mic pad: tap (release before TAP_MAX_MS) = talk; hold LONG_MS (10 s) = mute/unmute; in between = nothing ----
    if (mic.evPress) { micDown = now; micLong = false; micProg = false; }
    if (mic.touched && !micLong) {
      uint32_t held = now - micDown;
      if (held >= TOUCH_PANEL_LONG_MS) {
        micLong = true;
        if (micProg) { holdFbClear(); micProg = false; }
#if TOUCH_PANEL_TAP_MUTES
        talk(now);
#else
        toggleMute(now);
#endif
      } else if (held >= TOUCH_PANEL_HOLD_FB_FROM_MS) {
        int pct = (int)((held - TOUCH_PANEL_HOLD_FB_FROM_MS) * 100UL / (uint32_t)(TOUCH_PANEL_LONG_MS - TOUCH_PANEL_HOLD_FB_FROM_MS));
        if (pct > 100) pct = 100;
        holdFb(pct, now); displayVolume(pct); micProg = true;
      }
    }
    if (mic.evRelease) {
      if (micProg) { holdFbClear(); micProg = false; }   // released early: progress cancelled
      if (!micLong && now - micDown < TOUCH_PANEL_TAP_MAX_MS) {
#if TOUCH_PANEL_TAP_MUTES
        toggleMute(now);
#else
        talk(now);
#endif
      } else if (!micLong) Serial.printf("[touch] mic pad released after %lu ms: neither tap nor %d ms hold, ignored\n", (unsigned long)(now - micDown), TOUCH_PANEL_LONG_MS);
    }
    if (touchPanelBtn) { if (!btnUntil) btnUntil = now + 150; else if ((int32_t)(now - btnUntil) >= 0) { touchPanelBtn = false; btnUntil = 0; } }

    // ---- slider: tap = step, hold = repeat, swipe between the two pads = bigger step ----
    // Decisions use "qualified contacts" (>= SWIPE_SUSTAIN_MS above enter) on BOTH pads. A tap is committed only when its pad has been quiet for
    // TAP_DEFER_MS and the other pad had no contact; a contact on the other pad before that (or overlapping) = ONE swipe, no taps.
    // Direction: the pad that was touched first is the start (vol-(1) -> vol+(2) = up, vol+(2) -> vol-(1) = down).
    if (minus.evPress) mPress = true;
    if (plus.evPress) pPress = true;
    switch (sl) {
      case SL_IDLE:
        if (minus.qHave || plus.qHave) { slT0 = now; sl = SL_PEND; TDBG("[touchsl] contact start: %s%s\n", minus.qHave ? "vol-(1) " : "", plus.qHave ? "vol+(2)" : ""); }
        break;
      case SL_PEND: {
        bool mQ = minus.qHave, pQ = plus.qHave;
        if (mQ && pQ) {   // both pads touched inside the window (or overlapping): one swipe
          int32_t g = (int32_t)(plus.qStart - minus.qStart);   // > 0: minus first
          bool up; const char *how = "order";
          if (g >= (int32_t)(1000 / TOUCH_PANEL_HZ) || -g >= (int32_t)(1000 / TOUCH_PANEL_HZ)) up = g > 0;
          else {   // same sample: the larger peak is where the finger started
            float a = minus.qPeak, b = plus.qPeak, r = (b - a) / (a + b + 0.001f); how = "tie->peak";
            if (fabsf(r) < TOUCH_PANEL_SWIPE_TIE_RATIO) { TDBG("[touchsl] swipe IGNORED: both pads started together, peaks %.1f%% / %.1f%% too balanced\n", (double)a, (double)b); sl = SL_SWALLOW; break; }
            up = r < 0;
          }
          TDBG("[touchsl] SWIPE %s: first pad %s (peak %.1f%%), second pad %s started %ld ms %s (peak %.1f%%), decided by %s -> one step of %d, no taps\n",
               up ? "UP" : "DOWN", up ? "vol-(1)" : "vol+(2)", (double)(up ? minus.qPeak : plus.qPeak), up ? "vol+(2)" : "vol-(1)", (long)(g < 0 ? -g : g), g == 0 ? "(same sample)" : "later",
               (double)(up ? plus.qPeak : minus.qPeak), how, TOUCH_PANEL_VOL_SWIPE_STEP);
          volStep(up ? TOUCH_PANEL_VOL_SWIPE_STEP : -TOUCH_PANEL_VOL_SWIPE_STEP, now, "swipe"); sl = SL_SWALLOW;
        } else {
          Pad &A = mQ ? minus : plus, &B = mQ ? plus : minus; bool aPress = mQ ? mPress : pPress; int aDir = mQ ? -1 : +1;
          bool aActive = A.touched || A.runN > 0, bActive = B.touched || B.runN > 0;
          if (A.touched && aPress && !bActive && now - A.pressMs >= TOUCH_PANEL_VOL_HOLD_DELAY_MS) {   // still held, other pad quiet: it is a hold
            TDBG("[touchsl] HOLD on %s after %lu ms, no contact on the other pad -> first step, then repeat\n", A.name, (unsigned long)(now - A.pressMs));
            volStep(aDir * TOUCH_PANEL_VOL_TAP_STEP, now, "hold"); slT0 = A.pressMs; slNext = now + TOUCH_PANEL_VOL_REPEAT_MS; rp = &A; sl = SL_REPEAT;
          } else if (!aActive && !bActive && now - A.lastAct >= TOUCH_PANEL_TAP_DEFER_MS) {   // window closed: the other pad stayed quiet
            if (aPress) { TDBG("[touchsl] TAP on %s committed: quiet for %lu ms (window %d ms), other pad silent\n", A.name, (unsigned long)(now - A.lastAct), TOUCH_PANEL_TAP_DEFER_MS);
              volStep(aDir * TOUCH_PANEL_VOL_TAP_STEP, now, "tap"); }
            else TDBG("[touchsl] short contact on %s (< %d ms confirmed press), ignored\n", A.name, TOUCH_PANEL_SUSTAIN_MS);
            sl = SL_SWALLOW;
          }
        }
        break; }
      case SL_REPEAT: {
        Pad &f = *rp, &o = (rp == &plus) ? minus : plus;
        if (!f.touched || o.touched || now - slT0 > TOUCH_PANEL_VOL_REPEAT_MAX_MS) { TDBG("[touchsl] repeat ends (%s)\n", !f.touched ? "released" : (o.touched ? "other pad touched" : "max time")); sl = SL_SWALLOW; }
        else if ((int32_t)(now - slNext) >= 0) { volStep((rp == &plus ? +1 : -1) * TOUCH_PANEL_VOL_REPEAT_STEP, now, "hold"); slNext = now + TOUCH_PANEL_VOL_REPEAT_MS; }
        break; }
      case SL_SWALLOW:
        if (!minus.touched && !plus.touched && minus.runN == 0 && plus.runN == 0) {   // everything released: forget this gesture's contacts
          minus.qHave = plus.qHave = false; mPress = pPress = false; sl = SL_IDLE;
        }
        break;
    }
    if (volPending && now - volLastMs >= TOUCH_PANEL_VOL_COMMIT_MS && sl != SL_REPEAT) {   // flash wear: one NVS write per gesture
      volPending = false; touchVolumeCommit();
#if TOUCH_PANEL_BEEP
      touchPanelBeepReq = true;
#endif
    }
#if TOUCH_PANEL_DEBUG
    if (now - dbgAt >= TOUCH_PANEL_DEBUG_MS) { dbgAt = now;
      Serial.printf("[touchdbg] mic raw=%u base=%.0f d=%+.1f%% | vol- raw=%u base=%.0f d=%+.1f%% | vol+ raw=%u base=%.0f d=%+.1f%% | sl=%d\n",
        (unsigned)mic.raw, (double)mic.baseline, (double)mic.delta, (unsigned)minus.raw, (double)minus.baseline, (double)minus.delta,
        (unsigned)plus.raw, (double)plus.baseline, (double)plus.delta, (int)sl); }
    if (sl != SL_IDLE || minus.runN || plus.runN) {   // slider trace, every sample while a slider pad is in contact or a gesture is open
      static const char *SLN[] = {"IDLE", "PEND", "REPEAT", "SWALLOW"};
      Serial.printf("[touchsl] %s vol-: d=%+.1f%% run=%d%s%s | vol+: d=%+.1f%% run=%d%s%s\n", SLN[sl], (double)minus.delta, minus.runN, minus.qual ? " Q" : "", minus.touched ? " PRESS" : "",
        (double)plus.delta, plus.runN, plus.qual ? " Q" : "", plus.touched ? " PRESS" : ""); }
#else
    (void)dbgAt;
#endif
    vTaskDelay(pdMS_TO_TICKS(1000 / TOUCH_PANEL_HZ));
  }
}

void touchPanelBegin(int pinMuteSwitch) {
  g_pinMute = pinMuteSwitch;
  if (touch_pad_init() != ESP_OK) { Serial.println("[touch] init failed"); return; }
  touch_pad_set_fsm_mode(TOUCH_FSM_MODE_TIMER);
  touch_pad_set_voltage(TOUCH_HVOLT_2V7, TOUCH_LVOLT_0V5, TOUCH_HVOLT_ATTEN_0V5);   // glove settings
  touch_pad_set_charge_discharge_times(500);
  touch_pad_denoise_t dn = {}; dn.grade = TOUCH_PAD_DENOISE_BIT4; dn.cap_level = TOUCH_PAD_DENOISE_CAP_L4;
  touch_pad_denoise_set_config(&dn); touch_pad_denoise_enable();
  if (touch_pad_config(TOUCH_PAD_NUM14) != ESP_OK || touch_pad_config(TOUCH_PAD_NUM1) != ESP_OK || touch_pad_config(TOUCH_PAD_NUM2) != ESP_OK) {
    Serial.println("[touch] config of TOUCH14/1/2 failed"); return;
  }
  if (touch_pad_fsm_start() != ESP_OK) { Serial.println("[touch] fsm_start failed"); return; }
  xTaskCreatePinnedToCore(touchTask, "touch", 4096, NULL, 1, NULL, 0);
  Serial.printf("[touch] mic GPIO14, vol- GPIO1, vol+ GPIO2, %d Hz, enter +%.0f/+%.0f/+%.0f%%; tap %s, hold %d ms %s; slider tap %d, hold %d, swipe %d, tap defer %d ms, swipe sustain %d ms (debug %s)\n",
    TOUCH_PANEL_HZ, (double)TOUCH_PANEL_ENTER_PCT_MIC, (double)TOUCH_PANEL_ENTER_PCT_MINUS, (double)TOUCH_PANEL_ENTER_PCT_PLUS,
    TOUCH_PANEL_TAP_MUTES ? "mute" : "talk", TOUCH_PANEL_LONG_MS, TOUCH_PANEL_TAP_MUTES ? "talk" : "mute",
    TOUCH_PANEL_VOL_TAP_STEP, TOUCH_PANEL_VOL_REPEAT_STEP, TOUCH_PANEL_VOL_SWIPE_STEP, TOUCH_PANEL_TAP_DEFER_MS, TOUCH_PANEL_SWIPE_SUSTAIN_MS, TOUCH_PANEL_DEBUG ? "on" : "off");
}
#endif
