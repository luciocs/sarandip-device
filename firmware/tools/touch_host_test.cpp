// SPDX-License-Identifier: Apache-2.0
// Host test of the touch gestures: runs the real src/touch_panel.cpp (padStep + gesture engine) against synthetic raw data.
// Run: ./touchtest (all scenarios) or ./touchtest slider (only the slider scenarios from 127 s on)
// Build: c++ -std=c++17 -O1 -DSARANDIP_TOUCH_PANEL -Itools/stubs -Iinclude tools/touch_host_test.cpp -o /tmp/touchtest && /tmp/touchtest
#include "Arduino.h"
#include "driver/touch_sensor_legacy.h"
uint32_t g_now = 0; int g_swLevel = HIGH; uint32_t g_raw[16]; HostSerial Serial;
static int g_vol = 80, g_commits = 0;
int touchVolumeGet() { return g_vol; }
void touchVolumeSet(int v) { g_vol = v; }
void touchPanelTalk() {}
void touchVolumeCommit() { g_commits++; std::printf("%7u ms  [nvs] commit vol=%d\n", g_now, g_vol); }

#include "../src/touch_panel.cpp"   // displayVolume() is the empty inline stub here (no -DSARANDIP_DISPLAY)

// scenario: per-pad touched level in percent over baseline, as a function of time
static const uint32_t BASE[3] = {31000, 24500, 24800};   // mic(14), minus(1), plus(2): arbitrary raw counts, only ratios matter
struct Seg { uint32_t t0, t1; int pad; float pct; };
static Seg segs[64]; static int nseg = 0;
static void touch(int pad, uint32_t t0, uint32_t dur, float pct = 14.0f) { segs[nseg++] = {t0, t0 + dur, pad, pct}; }
static float level(int pad, uint32_t t) {   // finger approaches in ~100 ms, leaves with a slow tail (as on the glove)
  float v = 0;
  for (int i = 0; i < nseg; i++) if (segs[i].pad == pad) {
    if (t >= segs[i].t0 && t < segs[i].t1) { float r = (t - segs[i].t0) / 100.0f; if (r > 1) r = 1; v = fmaxf(v, segs[i].pct * r); }
    else if (t >= segs[i].t1 && t < segs[i].t1 + 1500) { float r = 1.0f - (t - segs[i].t1) / 150.0f; v = fmaxf(v, segs[i].pct * (r > 0 ? r : 0) + (r > 0 ? 0 : 1.2f * expf(-(float)(t - segs[i].t1 - 150) / 400.0f))); }
  }
  return v;
}
static uint32_t END = 0; static int hist_btn = 0; static uint32_t btnOnAt = 0, btnOffAt = 0;
void vTaskDelay(uint32_t ms) {
  static uint32_t seed = 7; auto noise = [&]() { seed = seed * 1664525u + 1013904223u; return ((seed >> 16) & 0xFF) / 255.0f - 0.5f; };
  g_now += ms; g_swLevel = (g_now >= 112000 && g_now < 124000) ? LOW : HIGH;   // GPIO9 switch closed 20.5-23 s
  // slow drift +0.03% per second on all pads + 0.25% noise
  for (int p = 0; p < 3; p++) { int ch = p == 0 ? 14 : p; float pct = level(p, g_now) + 0.03f * g_now / 1000.0f + 0.25f * noise(); g_raw[ch] = (uint32_t)(BASE[p] * (1.0f + pct / 100.0f)); }
  { static int lastK = -1, lastL = -1; if (touchFbKind == 3 && (int32_t)(touchFbUntil - g_now) > 0) { if (lastK != 3 || abs((int)touchFbLevel - lastL) >= 20) { std::printf("%7u ms  [fb] hold progress %d%%\n", g_now, (int)touchFbLevel); lastL = touchFbLevel; } lastK = 3; } else if (lastK == 3) { std::printf("%7u ms  [fb] hold progress cleared\n", g_now); lastK = 0; lastL = -1; } }
  if (touchPanelBtn && !btnOnAt) btnOnAt = g_now; if (!touchPanelBtn && btnOnAt && !btnOffAt) { btnOffAt = g_now; std::printf("%7u ms  -> emulated BOOT press lasted %u ms\n", g_now, btnOffAt - btnOnAt); }
  if (g_now >= END) throw HostEnd{};
}
static void mark(const char *s) { std::printf("\n--- %s\n", s); }
int main(int argc, char **) {   // any argument = run only the slider scenarios (a clean pad history)
  for (int i = 0; i < 16; i++) g_raw[i] = 30000;
  // t=0..1000 warm-up (no touch). Scenarios:
  touch(0, 2000, 300);                 // mic tap 300 ms            -> talk
  touch(0, 4000, 1400);                // mic hold 1.4 s            -> nothing (between tap and 10 s)
  touch(0, 7000, 5000);                // mic hold 5 s              -> nothing
  touch(0, 14000, 10400);              // mic hold 10.4 s           -> mute (soft) at 10 s
  touch(0, 26000, 10600);              // mic hold 10.6 s           -> unmute at 10 s
  touch(0, 38000, 1400);               // hold 1.4 s while muted    -> stays muted, nothing
  touch(0, 41000, 9500);               // hold 9.5 s while muted    -> released before 10 s: stays muted
  touch(0, 52000, 10500);              // hold 10.5 s               -> mute again
  touch(0, 64000, 10500);              // hold 10.5 s               -> unmute
  touch(1, 76000, 250);                // minus tap                 -> vol -5
  touch(2, 77500, 250);                // plus tap                  -> vol +5
  touch(2, 79000, 1000);               // plus hold 1 s             -> +5 then repeats of +2
  touch(1, 82500, 200, 14); touch(2, 82620, 200, 14);   // swipe minus -> plus   -> +10
  touch(2, 84500, 200, 14); touch(1, 84620, 200, 14);   // swipe plus -> minus   -> -10
  touch(1, 87000, 300, 4.0f);          // weak touch below +8%: ignored
  touch(1, 89000, 34000);              // object left on the pad: stuck, re-baseline after TOUCH_PANEL_STUCK_MS
  touch(0, 113000, 11000);             // hold 11 s with the GPIO9 switch closed: refused at 10 s
  if (argc > 1) nseg = 0;
  // ---- slider scenarios (times in ms) ----
  touch(1, 127000, 200, 14); touch(2, 127120, 200, 14);   // 127 s swipe vol- -> vol+, overlapping          -> ONE swipe UP (+10), no taps
  touch(2, 129000, 200, 14); touch(1, 129120, 200, 14);   // 129 s swipe vol+ -> vol-, overlapping          -> ONE swipe DOWN (-10)
  touch(1, 131000, 150, 14); touch(2, 131280, 150, 14);   // 131 s fast swipe, ~130 ms gap between contacts -> ONE swipe UP
  touch(1, 133000, 250, 14); touch(2, 134600, 250, 14);   // 133 s tap vol-, 1.6 s later tap vol+            -> TWO taps (-5, +5)
  touch(1, 136000, 250, 14); touch(2, 136550, 250, 14);   // 136 s tap vol-, other pad 300 ms after release  -> inside the window: swipe UP
  touch(1, 139000, 1300, 14);                             // 139 s hold vol- 1.3 s                           -> first step, then repeats
  touch(1, 142000, 160, 14); touch(2, 142040, 160, 14);   // 142 s both pads almost together, peaks equal    -> ambiguous: ignored
  touch(2, 144000, 80, 14);                               // 144 s very short contact (80 ms)                -> nothing
  END = 148000;
  try {
    Serial.println("start");
    touchPanelBegin(9);
    touchTask(nullptr);
  } catch (HostEnd &) {}
  std::printf("\nfinal volume %d, nvs commits %d, soft mute %d, last ring level %d\n", g_vol, g_commits, (int)touchSoftMute, (int)touchFbLevel);
}
