// SPDX-License-Identifier: Apache-2.0
// Capacitive touch panel: mic pad (GPIO14 / TOUCH14) and volume slider (minus GPIO1 / TOUCH1, plus GPIO2 / TOUCH2).
// Build flag: -DSARANDIP_TOUCH_PANEL (off = every call below is an empty stub and src/touch_panel.cpp compiles to nothing).
//
// Detection is the wrist-pad calibration of touch_test.cpp (22/11/2026, confirmed through a closed PLA case):
// 20 Hz, enter at +8% vs the settled baseline (sign-agnostic), 150 ms sustain, release at 50% of the press peak or a
// drop of 12 points in 100 ms (2 samples to confirm), baseline = mean of the first 20 samples, then slow drift
// (alpha 0.02) only while |delta| <= 3%, frozen during the release tail, re-press = +8% rise from the post-release trough.
// Slider gestures are decided on "qualified contacts" (>= TOUCH_PANEL_SWIPE_SUSTAIN_MS above enter) of both pads: a tap is committed
// only after TOUCH_PANEL_TAP_DEFER_MS without activity on the other pad; activity on the other pad inside that window (or overlapping) = one swipe.
// Everything is a #define; times are in milliseconds and converted to samples, so TOUCH_PANEL_HZ can change.
#pragma once
#include <stdint.h>

#ifdef SARANDIP_TOUCH_PANEL

#ifndef TOUCH_PANEL_HZ
#define TOUCH_PANEL_HZ 20
#endif
// ---- per-pad enter threshold (percent vs baseline). The glove value is 8; the slider triangles are untested. ----
#ifndef TOUCH_PANEL_ENTER_PCT_MIC
#define TOUCH_PANEL_ENTER_PCT_MIC 8.0f
#endif
#ifndef TOUCH_PANEL_ENTER_PCT_MINUS
#define TOUCH_PANEL_ENTER_PCT_MINUS 8.0f
#endif
#ifndef TOUCH_PANEL_ENTER_PCT_PLUS
#define TOUCH_PANEL_ENTER_PCT_PLUS 8.0f
#endif
// ---- glove calibration (same names/values as touch_test.cpp, in ms where it was in samples at 20 Hz) ----
#ifndef TOUCH_PANEL_SUSTAIN_MS
#define TOUCH_PANEL_SUSTAIN_MS 150         // press must stay above enter this long (3 samples)
#endif
#ifndef TOUCH_PANEL_PEAK_RELEASE
#define TOUCH_PANEL_PEAK_RELEASE 0.50f     // release when |delta| falls below 50% of the press peak
#endif
#ifndef TOUCH_PANEL_SLOPE_PTS
#define TOUCH_PANEL_SLOPE_PTS 12.0f        // ...or drops this many points over TOUCH_PANEL_SLOPE_MS
#endif
#ifndef TOUCH_PANEL_SLOPE_MS
#define TOUCH_PANEL_SLOPE_MS 100
#endif
#ifndef TOUCH_PANEL_RELEASE_CONFIRM_MS
#define TOUCH_PANEL_RELEASE_CONFIRM_MS 100 // 2 samples
#endif
#ifndef TOUCH_PANEL_SETTLE_PCT
#define TOUCH_PANEL_SETTLE_PCT 3.0f        // "truly settled": baseline may follow only inside this band
#endif
#ifndef TOUCH_PANEL_SETTLE_MS
#define TOUCH_PANEL_SETTLE_MS 300          // 6 samples near 0% to leave the release tail
#endif
#ifndef TOUCH_PANEL_REPRESS_SUSTAIN_MS
#define TOUCH_PANEL_REPRESS_SUSTAIN_MS 150
#endif
#ifndef TOUCH_PANEL_WARMUP
#define TOUCH_PANEL_WARMUP 20              // samples averaged for the boot baseline (1 s). Do not touch the pads at boot.
#endif
#ifndef TOUCH_PANEL_BASELINE_ALPHA
#define TOUCH_PANEL_BASELINE_ALPHA 0.02f
#endif
#ifndef TOUCH_PANEL_STUCK_MS
#define TOUCH_PANEL_STUCK_MS 20000         // new here: a "press" longer than this (water, object, baseline taken while touched) re-baselines
#endif
// ---- gestures ----
#ifndef TOUCH_PANEL_LONG_MS
#define TOUCH_PANEL_LONG_MS 10000          // mic pad: hold this long = mute / unmute by touch (12/12/2026: was 900; ~10 s to avoid accidental muting)
#endif
#ifndef TOUCH_PANEL_TAP_MAX_MS
#define TOUCH_PANEL_TAP_MAX_MS 900         // mic pad: release before this = tap (talk). Release between TAP_MAX_MS and LONG_MS = nothing
#endif
#ifndef TOUCH_PANEL_HOLD_FB_FROM_MS
#define TOUCH_PANEL_HOLD_FB_FROM_MS 1000   // mic pad: hold progress (ring + display arc filling) starts being shown after this
#endif
#ifndef TOUCH_PANEL_STUCK_MARGIN_MS
#define TOUCH_PANEL_STUCK_MARGIN_MS 5000   // the stuck re-baseline never runs earlier than LONG_MS + this margin
#endif
#ifndef TOUCH_PANEL_TAP_MUTES
#define TOUCH_PANEL_TAP_MUTES 0            // 0: tap = talk (BOOT button), long = mute. 1: tap = mute, long = talk
#endif
// ---- slider swipe detection: a tap is only committed after a quiet window; any activity on the other pad = one swipe ----
#ifndef TOUCH_PANEL_TAP_DEFER_MS
#define TOUCH_PANEL_TAP_DEFER_MS 300       // a tap (and the "swipe window") closes this long after the pad went quiet; the other pad touched before = swipe, no tap. 250..350 is sensible
#endif
#ifndef TOUCH_PANEL_SWIPE_SUSTAIN_MS
#define TOUCH_PANEL_SWIPE_SUSTAIN_MS 100   // slider pads only, for the swipe decision: contact >= enter for this long counts as a touch (2 samples at 20 Hz; the normal 150 ms SUSTAIN is too long for the brief contact of a swipe). Taps/holds still need the full SUSTAIN_MS. Do not go below 1000/TOUCH_PANEL_HZ
#endif
#ifndef TOUCH_PANEL_SWIPE_TIE_RATIO
#define TOUCH_PANEL_SWIPE_TIE_RATIO 0.25f  // both pads first seen in the same sample: the larger peak is the "first" pad; |difference| / sum below this = ambiguous, swipe ignored
#endif
#ifndef TOUCH_PANEL_VOL_TAP_STEP
#define TOUCH_PANEL_VOL_TAP_STEP 5         // volume points (0..100, 80 = unity gain) per tap
#endif
#ifndef TOUCH_PANEL_VOL_SWIPE_STEP
#define TOUCH_PANEL_VOL_SWIPE_STEP 10      // per swipe between the two pads
#endif
#ifndef TOUCH_PANEL_VOL_REPEAT_STEP
#define TOUCH_PANEL_VOL_REPEAT_STEP 2      // per repeat while a pad is held
#endif
#ifndef TOUCH_PANEL_VOL_HOLD_DELAY_MS
#define TOUCH_PANEL_VOL_HOLD_DELAY_MS 450  // pad confirmed this long = a hold: first step (+-TAP_STEP) now, then repeats. Until then the press is still undecided (could become a swipe)
#endif
#ifndef TOUCH_PANEL_VOL_REPEAT_MS
#define TOUCH_PANEL_VOL_REPEAT_MS 140
#endif
#ifndef TOUCH_PANEL_VOL_REPEAT_MAX_MS
#define TOUCH_PANEL_VOL_REPEAT_MAX_MS 4000 // stop repeating after this long (an object left on a pad must not drain the volume)
#endif
#ifndef TOUCH_PANEL_VOL_MIN
#define TOUCH_PANEL_VOL_MIN 10             // never reach 0 by touch: the device would look dead
#endif
#ifndef TOUCH_PANEL_VOL_COMMIT_MS
#define TOUCH_PANEL_VOL_COMMIT_MS 1200     // NVS write (existing server-volume key) and the confirmation tone this long after the last step
#endif
#ifndef TOUCH_PANEL_VOL_HOLD_MS
#define TOUCH_PANEL_VOL_HOLD_MS 1800000    // after a local change, ignore the server "volume" key for 30 min (0 = server always wins)
#endif
#ifndef TOUCH_PANEL_FB_MS
#define TOUCH_PANEL_FB_MS 1400             // ring + display volume overlay time
#endif
#ifndef TOUCH_PANEL_BEEP
#define TOUCH_PANEL_BEEP 1                 // confirmation tone at the new volume (idle only)
#endif
#ifndef TOUCH_PANEL_DEBUG
#define TOUCH_PANEL_DEBUG 0                // 1: print raw/baseline/delta of the 3 pads every TOUCH_PANEL_DEBUG_MS, plus [touchsl] lines for every slider sample and gesture decision (for recalibration)
#endif
#ifndef TOUCH_PANEL_DEBUG_MS
#define TOUCH_PANEL_DEBUG_MS 250
#endif

void touchPanelBegin(int pinMuteSwitch);       // creates the task "touch" (core 0, priority 1, 4 KB stack)
extern volatile bool touchPanelBtn;            // emulated BOOT press (held ~150 ms by a mic-pad tap)
extern volatile bool touchSoftMute;            // mic muted by touch; the GPIO9 switch is the other, stronger source
extern volatile bool touchPanelBeepReq;        // consumed by loop(): confirmation tone
extern volatile uint32_t touchFbUntil;         // ring feedback until this millis()
extern volatile uint8_t touchFbKind, touchFbLevel;   // 1 = volume (level 0..100), 2 = refused (red), 3 = mic-pad hold progress (0..100)
inline bool touchSoftMuted() { return touchSoftMute; }
inline bool touchPanelBtnHeld() { return touchPanelBtn; }
// implemented in main.cpp on top of the existing volume path (srd.volume + volumePersist -> NVS)
int touchVolumeGet();
void touchVolumeSet(int v);        // RAM only, takes effect now
void touchVolumeCommit();          // NVS write
void touchPanelTalk();            // mic-pad tap (main.cpp: touchHandlePress(), the wrist-pad policy)
#else
inline void touchPanelBegin(int) {}
inline bool touchSoftMuted() { return false; }
inline bool touchPanelBtnHeld() { return false; }
#endif
