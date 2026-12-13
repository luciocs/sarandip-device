// SPDX-License-Identifier: Apache-2.0
// Round-display face: software face renderer + animation (no Arduino, no LovyanGFX). The same code runs on the ESP32-S3 and on the PC
// (tools/face_host_test.cpp renders the preview video from it). Faces are drawn on a 1024-unit design grid
// scaled to the 240x240 GC9A01, in the same palette as the LED ring (ring_palette.h): blue by default, amber with -DRING_PALETTE_YELLOW.
//
// Pipeline per frame: animStep() moves springs/timers -> buildScene() emits <= 28 anti-aliased primitives -> the driver compares
// them with the last drawn scene (diffMask) and only re-renders and pushes the 30x30 tiles that changed (renderRect).
#pragma once
#include <stdint.h>
#include <math.h>
#include <string.h>

// Idle / ambient listening alternates between the logo and the animated face. Each phase lasts a random time in this range.
#ifndef DISPLAY_IDLE_ALT_MIN_MS
#define DISPLAY_IDLE_ALT_MIN_MS 8000
#endif
#ifndef DISPLAY_IDLE_ALT_MAX_MS
#define DISPLAY_IDLE_ALT_MAX_MS 25000
#endif

// "Sarandip unreachable / 401" (in.noServer) used to blink an orange dot at the top of the idle face (mirror of LED 0). It is a server-status
// indicator, NOT the privacy indicator (that is the breathing ring). Off by default so idle stays clean; the LED ring still blinks it.
// -DDISPLAY_NOSERVER_DOT=1 brings the dot back.
// Speaking face: 0 = eyes + 9 bars. 1 = friendly eyes + mouth that opens with the audio level,
// 2 = soft equalizer of 5 rounded bars (centre-out wave), 3 = ripples sent from a small speaker dot (loud syllables send brighter waves).
// Styles 1..3 are driven by the real playback level (In.lvl, RMS of the reply PCM computed in writeSpk) with a procedural fallback.
#ifndef DISPLAY_SPEAK_STYLE
#define DISPLAY_SPEAK_STYLE 1   // A (mouth) is the default
#endif
// Listening face: 0 = mic icon. 1 = attentive eyes + breathing ring, no icon. 2 = eyes + 5 soft dots under
// them that follow the mic level (the eyes lean in a little when voice is detected). 3 = eyes leaning to one side, an "ear" ripple on the right that
// follows the mic level, and the ring is a timer that drains with the no-speech timeout.
#ifndef DISPLAY_LISTEN_STYLE
#define DISPLAY_LISTEN_STYLE 2   // L2 (soft dots following the mic level) is the default
#endif
#define DISPLAY_ENV_N 28   // envelope history: 28 samples x 45 ms (1.26 s)
#ifndef DISPLAY_NOSERVER_DOT
#define DISPLAY_NOSERVER_DOT 0
#endif

namespace facedsp {

enum DState : uint8_t { D_BOOT = 0, D_IDLE, D_MUTED, D_LISTENING, D_THINKING, D_SPEAKING, D_ERROR };   // same order as State in main.cpp

struct In {                 // snapshot of the LED flags (see ledTask)
  uint8_t state = D_BOOT;
  bool paused = false;      // room paused by the server
  bool amb = false;         // ambient listening is on (the ring is the privacy indicator)
  bool ambSpeech = false;   // speech being captured
  bool noServer = false;    // Sarandip unreachable
  bool muteSwitch = false;  // GPIO9 reads LOW (physical switch closed) or the touch mute is on
  int16_t vol = -1;         // 0..100 while the volume overlay is shown (touch slider), -1 = hidden
  int16_t mic = -1;         // listening: mic level above the noise floor 0..255 (RMS of the question capture), -1 = unknown (procedural)
  int16_t micRem = -1;      // listening: time left before the no-speech timeout 255..0 (255 once speech started), -1 = unknown
  bool smile = false;       // speaking: smile / laugh variant (emotion tag from the server)
  int16_t lvl = -1;         // 0..255 playback level (RMS of the reply PCM before the volume gain), -1 = unknown (procedural speech)
};

static const int W = 240, H = 240, STRIP = 12, TILE = 30, TILES = 8;
static const float K = 240.0f / 1024.0f;   // design grid -> pixels
static const float PI_F = 3.14159265f;
static const int MAX_PRIMS = 28;

static inline uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) { return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)); }

enum Kind : uint8_t { K_RBOX, K_DISC, K_SEG, K_ARC, K_TRI, K_BMP };
struct Prim {
  uint8_t kind; uint16_t col; uint8_t a;       // colour (565) and opacity 0..255
  float p[10];
  int16_t x0, y0, x1, y1;                       // bbox, pixels
  const uint8_t *bmp; int bw, bh;
};
static inline void markBox(uint64_t &m, int x0, int y0, int x1, int y1) {   // pixels, [x0,x1) x [y0,y1)
  if (x1 <= x0 || y1 <= y0) return;
  int tx0 = x0 / TILE, tx1 = (x1 - 1) / TILE, ty0 = y0 / TILE, ty1 = (y1 - 1) / TILE;
  if (tx0 < 0) tx0 = 0; if (ty0 < 0) ty0 = 0; if (tx1 >= TILES) tx1 = TILES - 1; if (ty1 >= TILES) ty1 = TILES - 1;
  for (int ty = ty0; ty <= ty1; ty++) for (int tx = tx0; tx <= tx1; tx++) m |= 1ull << (ty * TILES + tx);
}
// Tiles touched by a primitive. Arcs mark only the tiles along their own centre line (a comet does not dirty the whole disc).
static uint64_t primTiles(const Prim &q) {
  uint64_t m = 0;
  if (q.kind != K_ARC) { markBox(m, q.x0, q.y0, q.x1, q.y1); return m; }
  float cx = q.p[0], cy = q.p[1], R = q.p[2], hw = q.p[3] + 1.5f, a0 = q.p[4], sw = q.p[5] > 6.5f ? 2.0f * PI_F : q.p[5];
  int n = (int)(sw * R / 4.0f) + 2;
  for (int i = 0; i <= n; i++) {
    float a = a0 + sw * i / n, c = cosf(a), s = sinf(a);
    for (int k = -1; k <= 1; k++) { float r = R + k * hw; int x = (int)(cx + c * r), y = (int)(cy + s * r); markBox(m, x - 1, y - 1, x + 2, y + 2); }
  }
  return m;
}
static uint64_t validTiles() {   // tiles that touch the round panel
  uint64_t m = 0;
  for (int ty = 0; ty < TILES; ty++) for (int tx = 0; tx < TILES; tx++) {
    float dx = fmaxf(0.0f, fabsf(tx * TILE + TILE / 2 - 120.0f) - TILE / 2), dy = fmaxf(0.0f, fabsf(ty * TILE + TILE / 2 - 120.0f) - TILE / 2);
    if (dx * dx + dy * dy <= 121.0f * 121.0f) m |= 1ull << (ty * TILES + tx);
  }
  return m;
}

static inline int16_t ci(float v) { if (!(v > -2000.0f)) v = -2000.0f; if (v > 2000.0f) v = 2000.0f; return (int16_t)v; }   // NaN/inf safe
struct Scene {
  Prim p[MAX_PRIMS]; int n = 0;
  uint16_t bg = 0;
  Prim *add(uint8_t kind, uint16_t col, uint8_t a) {
    if (n >= MAX_PRIMS || a == 0) return nullptr;
    Prim *q = &p[n++]; memset(q, 0, sizeof(Prim)); q->kind = kind; q->col = col; q->a = a; return q;
  }
  static void box(Prim *q, float x0, float y0, float x1, float y1) {
    q->x0 = ci(floorf(x0)); q->y0 = ci(floorf(y0)); q->x1 = ci(ceilf(x1)); q->y1 = ci(ceilf(y1));
    if (q->x0 < 0) q->x0 = 0; if (q->y0 < 0) q->y0 = 0; if (q->x1 > W) q->x1 = W; if (q->y1 > H) q->y1 = H;
  }
  // All coordinates below are in the 1024 design grid.
  void rbox(float cx, float cy, float w, float h, uint16_t col, uint8_t a = 255, float rr = 1.0f) {   // rr 1 = pill, <1 = rounded rectangle
    Prim *q = add(K_RBOX, col, a); if (!q) return;
    float hw = w * 0.5f * K, hh = h * 0.5f * K, r = fminf(hw, hh) * rr; cx *= K; cy *= K;
    q->p[0] = cx; q->p[1] = cy; q->p[2] = hw; q->p[3] = hh; q->p[4] = r; box(q, cx - hw - 1, cy - hh - 1, cx + hw + 1, cy + hh + 1);
  }
  void disc(float cx, float cy, float r, uint16_t col, uint8_t a = 255) {
    Prim *q = add(K_DISC, col, a); if (!q) return; cx *= K; cy *= K; r *= K;
    q->p[0] = cx; q->p[1] = cy; q->p[2] = r; box(q, cx - r - 1, cy - r - 1, cx + r + 1, cy + r + 1);
  }
  void seg(float x0, float y0, float x1, float y1, float w, uint16_t col, uint8_t a = 255) {   // round caps
    Prim *q = add(K_SEG, col, a); if (!q) return; x0 *= K; y0 *= K; x1 *= K; y1 *= K; float hw = w * 0.5f * K;
    q->p[0] = x0; q->p[1] = y0; q->p[2] = x1; q->p[3] = y1; q->p[4] = hw;
    box(q, fminf(x0, x1) - hw - 1, fminf(y0, y1) - hw - 1, fmaxf(x0, x1) + hw + 1, fmaxf(y0, y1) + hw + 1);
  }
  // Arc/ring around (cx,cy), radius R (centre line), thickness w. Angles in degrees, clockwise from 3 o'clock (screen y down).
  // sweep >= 360 = full ring. dashN > 0: dashN dashes per turn, each covering duty (0..1) of its slot.
  void arc(float cx, float cy, float R, float w, float a0deg, float sweepDeg, uint16_t col, uint8_t a = 255, int dashN = 0, float duty = 1.0f) {
    Prim *q = add(K_ARC, col, a); if (!q) return; cx *= K; cy *= K; R *= K; float hw = w * 0.5f * K;
    float a0 = fmodf(a0deg, 360.0f); if (a0 < 0) a0 += 360.0f;
    q->p[0] = cx; q->p[1] = cy; q->p[2] = R; q->p[3] = hw; q->p[4] = a0 * PI_F / 180.0f; q->p[5] = sweepDeg >= 359.9f ? 7.0f : sweepDeg * PI_F / 180.0f;
    q->p[6] = (float)dashN; q->p[7] = duty; box(q, cx - R - hw - 1, cy - R - hw - 1, cx + R + hw + 1, cy + R + hw + 1);
  }
  void tri(float x0, float y0, float x1, float y1, float x2, float y2, uint16_t col, uint8_t a = 255) {
    Prim *q = add(K_TRI, col, a); if (!q) return;
    float v[6] = {x0 * K, y0 * K, x1 * K, y1 * K, x2 * K, y2 * K};
    float area = (v[2] - v[0]) * (v[5] - v[1]) - (v[3] - v[1]) * (v[4] - v[0]); float s = area > 0 ? 1.0f : -1.0f;
    for (int i = 0; i < 3; i++) {   // inside-positive edge functions, normalised: n.x*x + n.y*y + c
      float ax = v[2 * i], ay = v[2 * i + 1], bx = v[2 * ((i + 1) % 3)], by = v[2 * ((i + 1) % 3) + 1];
      float ex = bx - ax, ey = by - ay, l = sqrtf(ex * ex + ey * ey); float nx = -ey / l * s, ny = ex / l * s;
      q->p[3 * i] = nx; q->p[3 * i + 1] = ny; q->p[3 * i + 2] = -(nx * ax + ny * ay);
    }
    box(q, fminf(v[0], fminf(v[2], v[4])) - 1, fminf(v[1], fminf(v[3], v[5])) - 1, fmaxf(v[0], fmaxf(v[2], v[4])) + 1, fmaxf(v[1], fmaxf(v[3], v[5])) + 1);
  }
  void bmp(const uint8_t *alpha, int bw, int bh, float cx, float cy, uint16_t col, uint8_t a = 255) {   // cx,cy in pixels
    Prim *q = add(K_BMP, col, a); if (!q) return; q->bmp = alpha; q->bw = bw; q->bh = bh;
    float x0 = cx - bw * 0.5f, y0 = cy - bh * 0.5f; q->p[0] = floorf(x0); q->p[1] = floorf(y0); box(q, q->p[0], q->p[1], q->p[0] + bw, q->p[1] + bh);
  }
};

// ---- rasteriser ----
static inline float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
static inline float fastAtan2(float y, float x) {   // 0..2*pi, error < 0.005 rad
  float ax = fabsf(x), ay = fabsf(y), mx = fmaxf(ax, ay), mn = fminf(ax, ay);
  if (mx == 0) return 0;
  float t = mn / mx; float a = t * (PI_F / 4.0f + 0.273f * (1.0f - t));
  if (ay > ax) a = PI_F / 2.0f - a; if (x < 0) a = PI_F - a; if (y < 0) a = -a;
  if (a < 0) a += 2.0f * PI_F; return a;
}
static inline uint16_t blend(uint16_t d, uint16_t s, uint32_t a) {   // a: 0..256
  uint32_t dr = d >> 11, dg = (d >> 5) & 63, db = d & 31, sr = s >> 11, sg = (s >> 5) & 63, sb = s & 31;
  dr = dr + (((int)(sr - dr) * (int)a) >> 8); dg = dg + (((int)(sg - dg) * (int)a) >> 8); db = db + (((int)(sb - db) * (int)a) >> 8);
  return (uint16_t)((dr << 11) | (dg << 5) | db);
}
static inline float segDist2(float px, float py, float ax, float ay, float bx, float by) {
  float vx = bx - ax, vy = by - ay, wx = px - ax, wy = py - ay, l2 = vx * vx + vy * vy;
  float t = l2 > 0 ? (wx * vx + wy * vy) / l2 : 0; t = t < 0 ? 0 : (t > 1 ? 1 : t);
  float dx = wx - t * vx, dy = wy - t * vy; return dx * dx + dy * dy;
}

// Renders the rectangle (rx,ry,rw,rh) into buf (rw*rh, native RGB565, stride rw).
static void renderRect(const Scene &s, uint16_t *buf, int rx, int ry, int rw, int rh) {
  for (int i = 0; i < rw * rh; i++) buf[i] = s.bg;
  for (int k = 0; k < s.n; k++) {
    const Prim &q = s.p[k];
    int xa = q.x0 > rx ? q.x0 : rx, xb = q.x1 < rx + rw ? q.x1 : rx + rw;
    int ya = q.y0 > ry ? q.y0 : ry, yb = q.y1 < ry + rh ? q.y1 : ry + rh;
    if (ya >= yb || xa >= xb) continue;
    for (int y = ya; y < yb; y++) {
      uint16_t *row = buf + (y - ry) * rw - rx; float py = y + 0.5f;
      for (int x = xa; x < xb; x++) {
        float px = x + 0.5f, c = 0;
        switch (q.kind) {
          case K_RBOX: {
            float qx = fabsf(px - q.p[0]) - (q.p[2] - q.p[4]), qy = fabsf(py - q.p[1]) - (q.p[3] - q.p[4]);
            float sd;
            if (qx <= 0 && qy <= 0) sd = fmaxf(qx, qy) - q.p[4];
            else { float ox = fmaxf(qx, 0), oy = fmaxf(qy, 0); sd = sqrtf(ox * ox + oy * oy) + fminf(fmaxf(qx, qy), 0) - q.p[4]; }
            c = clamp01(0.5f - sd); break; }
          case K_DISC: {
            float dx = px - q.p[0], dy = py - q.p[1], d2 = dx * dx + dy * dy, r = q.p[2];
            if (d2 <= (r - 0.5f) * (r - 0.5f)) c = 1; else if (d2 < (r + 0.5f) * (r + 0.5f)) c = clamp01(0.5f - (sqrtf(d2) - r));
            break; }
          case K_SEG: {
            float d2 = segDist2(px, py, q.p[0], q.p[1], q.p[2], q.p[3]), hw = q.p[4];
            if (d2 <= (hw - 0.5f) * (hw - 0.5f)) c = 1; else if (d2 < (hw + 0.5f) * (hw + 0.5f)) c = clamp01(0.5f - (sqrtf(d2) - hw));
            break; }
          case K_ARC: {
            float dx = px - q.p[0], dy = py - q.p[1], d2 = dx * dx + dy * dy, R = q.p[2], hw = q.p[3];
            float lo = R - hw - 0.5f, hi = R + hw + 0.5f; if (lo < 0) lo = 0;
            if (d2 < lo * lo || d2 > hi * hi) break;
            float sd = fabsf(sqrtf(d2) - R) - hw; c = clamp01(0.5f - sd);
            if (c <= 0) break;
            if (q.p[5] < 6.5f || q.p[6] > 0) {
              float rel = fastAtan2(dy, dx) - q.p[4]; if (rel < 0) rel += 2.0f * PI_F;
              if (q.p[5] < 6.5f && rel > q.p[5]) { c = 0; break; }
              if (q.p[6] > 0) { float slot = rel * q.p[6] / (2.0f * PI_F); slot -= floorf(slot); if (slot > q.p[7]) c = 0; }
            }
            break; }
          case K_TRI: {
            float d0 = q.p[0] * px + q.p[1] * py + q.p[2], d1 = q.p[3] * px + q.p[4] * py + q.p[5], d2v = q.p[6] * px + q.p[7] * py + q.p[8];
            c = clamp01(fminf(d0, fminf(d1, d2v)) + 0.5f); break; }
          case K_BMP: {
            int bx = x - (int)q.p[0], by = y - (int)q.p[1];
            if (bx >= 0 && by >= 0 && bx < q.bw && by < q.bh) c = q.bmp[by * q.bw + bx] * (1.0f / 255.0f);
            break; }
        }
        if (c > 0) { uint32_t a = (uint32_t)(c * q.a * (256.0f / 255.0f)); if (a > 256) a = 256; row[x] = a >= 256 ? q.col : blend(row[x], q.col, a); }
      }
    }
  }
}

// Tiles to redraw between the last drawn scene and the new one (0 = nothing; all-valid = full redraw).
static bool primDiffers(const Prim &a, const Prim &b, float eps) {
  if (a.kind != b.kind || a.col != b.col || a.a != b.a || a.bmp != b.bmp) return true;
  for (int i = 0; i < 10; i++) if (fabsf(a.p[i] - b.p[i]) > eps) return true;
  return false;
}
static uint64_t diffMask(const Scene &drawn, const Scene &cur, float eps = 0.04f) {
  uint64_t all = validTiles();
  if (drawn.n != cur.n || drawn.bg != cur.bg) return all;
  uint64_t m = 0;
  for (int i = 0; i < cur.n; i++) {
    if (drawn.p[i].kind != cur.p[i].kind) return all;
    if (primDiffers(drawn.p[i], cur.p[i], eps)) m |= primTiles(drawn.p[i]) | primTiles(cur.p[i]);
  }
  return m & all;
}

// ---- face palette, matching the LED ring palette in ledTask (main.cpp): values at u = 255 ----
//   BY(u) = (u, u*190/255, 0)           yellow/amber: speaking, listening tail, comet
//   BW(u) = (u, u*235/255, u*200/255)   warm white: listening comet head, boot
//   BO(u) = (u, u*100/255, 0)           orange: thinking, "server unreachable" dot
//   BL(u) = (u, u*251/252, u*249/252)   off-white: ambient listening (and our idle eyes)
//   red (r,0,0): mute (14), error (35), room paused (14). Red is kept for these on purpose (safety), as on the LED.
struct Col { float r, g, b; };
#if defined(RING_PALETTE_YELLOW)
static const Col BY = {255, 190, 0}, BW = {255, 235, 200}, BO = {255, 100, 0}, BL = {255, 254, 252}, RED = {255, 0, 0};
#else   // default blue ring palette: BY -> light cyan (FC), BW -> cool white (FW), BO -> indigo (FI), BL -> cool off-white
static const Col BY = {15, 150, 255}, BW = {190, 215, 255}, BO = {70, 20, 255}, BL = {235, 242, 255}, RED = {255, 0, 0};
#endif
static const Col ORANGE = {255, 100, 0};   // "server unreachable" only, as on the ring
#ifndef DISPLAY_LOGO_RGB
#define DISPLAY_LOGO_RGB 255, 255, 255     // tint of the optional private idle logo (include/private/display_logo.h)
#endif
static const Col LOGO_TINT = {DISPLAY_LOGO_RGB};
static inline uint16_t toRgb(Col c, float level = 1.0f) {
  level = clamp01(level); return rgb((uint8_t)(c.r * level + 0.5f), (uint8_t)(c.g * level + 0.5f), (uint8_t)(c.b * level + 0.5f));
}
static inline Col lerpCol(Col a, Col b, float k) { return {a.r + (b.r - a.r) * k, a.g + (b.g - a.g) * k, a.b + (b.b - a.b) * k}; }
static inline uint8_t alpha8(float a) { a = clamp01(a); return (uint8_t)(a * 255.0f + 0.5f); }

// ---- animation state (springs, blink, gaze, logo/face alternation) ----
struct Spring {
  float x = 0, v = 0;
  void step(float target, float omega, float zeta, float dt) {   // damped spring; zeta < 1 overshoots (squash and stretch)
    int n = (int)(dt / 0.004f) + 1; float h = dt / n;
    for (int i = 0; i < n; i++) { float acc = omega * omega * (target - x) - 2.0f * zeta * omega * v; v += acc * h; x += v * h; }
  }
};
struct Anim {
  bool init = false; uint32_t last = 0, rng = 2463534242u;
  uint8_t st = D_BOOT; uint32_t since = 0;
  Spring ew, eh, sep, gx, gy, ey;          // eye width/height, half distance between eyes, gaze offset, vertical offset (design units)
  float faceA = 0, logoA = 0, extraA = 0;   // layer opacities 0..1
  Col eyeC = BL, ringC = BL;
  bool blinking = false; uint32_t blinkT0 = 0, nextBlink = 1500; uint8_t blinkLeft = 0; float blinkK = 0;
  uint32_t nextGaze = 800; float tgx = 0, tgy = 0;
  bool logoPhase = false, firstIdle = true; uint32_t phaseEnd = 0, phaseT0 = 0;
  float env = 0;                            // speech-like envelope for the speaking face
  float envS = 0, envH[DISPLAY_ENV_N] = {0}; uint32_t envHT = 0;
  float smileK = 0;                         // 0..1 eased smile amount (speaking)
  float micE = 0, micH[3] = {0}; uint32_t micHT = 0;   // listening styles 2/3: mic envelope and its history (45 ms steps)   // DISPLAY_SPEAK_STYLE >= 1: slow envelope, history (index 0 = newest)
  float u() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (rng & 0xFFFFFF) / 16777216.0f; }
  uint32_t range(uint32_t a, uint32_t b) { return a + (uint32_t)(u() * (b - a)); }
};

static const float EX = 205.0f, EYC = 400.0f, CX = 512.0f, RIM = 506.0f;   // eye half-distance, eye centre y, centre, outer ring edge

static void animStep(Anim &a, const In &in, uint32_t t, bool logoAvail, uint32_t seed = 0) {
  if (!a.init) {
    a.init = true; a.last = t; a.rng ^= seed * 2654435761u; if (!a.rng) a.rng = 1; a.since = t;
    a.ew.x = 40; a.eh.x = 14; a.sep.x = 24; a.ey.x = 512 - EYC;       // eyes start collapsed at the centre, where the logo is
    a.nextBlink = t + 1500; a.nextGaze = t + 800;
  }
  float dt = (t - a.last) * 0.001f; if (dt > 0.1f) dt = 0.1f; if (dt < 0) dt = 0; a.last = t;
  bool muted = in.state == D_MUTED && in.muteSwitch;   // privacy: the mute face needs the firmware state AND the physical switch
  uint8_t st = muted ? D_MUTED : (in.state == D_MUTED ? D_IDLE : in.state);
  if (st != a.st) {
    a.st = st; a.since = t; a.extraA = 0;
    if (st == D_IDLE) { a.logoPhase = a.firstIdle && logoAvail; a.firstIdle = false; a.phaseT0 = t; a.phaseEnd = t + a.range(DISPLAY_IDLE_ALT_MIN_MS, DISPLAY_IDLE_ALT_MAX_MS); }
    else a.logoPhase = false;
    if (st == D_SPEAKING || st == D_LISTENING) a.nextBlink = t + a.range(900, 2500);
#if DISPLAY_SPEAK_STYLE >= 1
    if (st == D_SPEAKING) { a.env = a.envS = 0; for (int i = 0; i < DISPLAY_ENV_N; i++) a.envH[i] = 0; a.envHT = t; }
#endif
  }
  bool idleLike = st == D_IDLE && !in.paused;
  if (idleLike && logoAvail && t >= a.phaseEnd) { a.logoPhase = !a.logoPhase; a.phaseT0 = t; a.phaseEnd = t + a.range(DISPLAY_IDLE_ALT_MIN_MS, DISPLAY_IDLE_ALT_MAX_MS); }
  if (!idleLike || !logoAvail) a.logoPhase = false;
  float ts = t * 0.001f;
  bool faceOn = st != D_BOOT && !a.logoPhase;
  bool grow = faceOn && a.logoA < 0.25f;   // the eyes start growing out of the logo only once it has mostly faded

  // gaze: quick saccades to random spots with a slow micro-drift on top
  if (t >= a.nextGaze) {
    float r = a.u();
    if (r < 0.3f) { a.tgx = 0; a.tgy = 0; } else { a.tgx = (a.u() * 2 - 1) * 62; a.tgy = (a.u() * 2 - 1) * 30 - 4; }
    a.nextGaze = t + a.range(700, 3200);
  }
  // blink at random intervals, sometimes twice in a row
  if (!a.blinking && t >= a.nextBlink) { a.blinking = true; a.blinkT0 = t; if (a.blinkLeft == 0 && a.u() < 0.2f) a.blinkLeft = 1; }
  if (a.blinking) {
    float p = (t - a.blinkT0) / 230.0f;
    if (p >= 1.0f) { a.blinking = false; a.blinkK = 0; a.nextBlink = a.blinkLeft ? t + 110 : t + a.range(2200, 6200); if (a.blinkLeft) a.blinkLeft--; }
    else { float e = p < 0.4f ? p / 0.4f : (p < 0.5f ? 1.0f : 1.0f - (p - 0.5f) / 0.5f); a.blinkK = e * e * (3 - 2 * e); }
  }

  // eye targets per state (design units)
  float tw = 150, th = 230, tsep = EX, tey = 0, tgx = 0, tgy = 0;
  Col eyeT = BL;
  switch (st) {
    case D_IDLE:
      if (in.paused) { tw = 165; th = 26; tey = 40; eyeT = lerpCol({0, 0, 0}, BL, 0.5f); }
      else { tw = 150; th = 230; tgx = a.tgx + 5 * sinf(ts * 1.3f) + 3 * sinf(ts * 3.1f); tgy = a.tgy + 4 * sinf(ts * 0.9f); eyeT = BL; }
      break;
    case D_LISTENING:
#if DISPLAY_LISTEN_STYLE == 0
      tw = 165; th = 280 * (1.0f + 0.03f * sinf(ts * 5.0f)); tey = -8; tgx = a.tgx * 0.25f; tgy = a.tgy * 0.25f; eyeT = BW; break;
#else
      { float g;   // mic level above the noise floor, 0..1 (procedural when unknown, e.g. the serial demo)
        if (in.mic >= 0) g = clamp01(sqrtf((float)in.mic * (1.0f / 200.0f)));
        else g = clamp01(1.4f * sinf(ts * 1.3f)) * fabsf(sinf(ts * 6.0f));
        a.micE += (g - a.micE) * (1 - expf(-dt / (g > a.micE ? 0.03f : 0.15f)));
        if (t - a.micHT >= 45) { a.micH[2] = a.micH[1]; a.micH[1] = a.micH[0]; a.micH[0] = a.micE; a.micHT = t; } }
#if DISPLAY_LISTEN_STYLE == 1
      tw = 178; th = 296 * (1.0f + 0.035f * sinf(ts * 2.6f)); tey = -10; tgx = a.tgx * 0.2f; tgy = a.tgy * 0.2f; eyeT = BW; break;
#elif DISPLAY_LISTEN_STYLE == 2
      tw = 165; th = (272 + 22 * a.micE) * (1.0f + 0.02f * sinf(ts * 2.6f)); tey = -8 - 6 * a.micE; tgx = a.tgx * 0.25f; tgy = a.tgy * 0.25f; eyeT = BW; break;
#else
      tw = 165; th = 285; tey = -8; tgx = 34 + 8 * sinf(ts * 1.1f); tgy = 6; eyeT = BW; break;
#endif
#endif
    case D_THINKING:   // narrowed, rounded-rectangle eyes looking up and scanning from side to side
      tw = 170; th = 118; { float ph = fmodf(ts / 1.7f, 2.0f), k = ph < 1.0f ? ph : ph - 1.0f;   // side -1..+1, held ~1.4 s, ~0.3 s to switch
        float sw = k < 0.82f ? 1.0f : 1.0f - 2.0f * (0.5f - 0.5f * cosf(PI_F * (k - 0.82f) / 0.18f));
        tgx = (ph < 1.0f ? -1.0f : 1.0f) * 95.0f * sw; tgy = -82 + 4 * sinf(ts * 2.3f); tey = -6; eyeT = BO; break; }
    case D_SPEAKING: {
#if DISPLAY_SPEAK_STYLE >= 1
      // audio-driven: fast attack (35 ms), slower release (110 ms); the old 17 Hz term aliased at 20 fps and made the eyes jitter
      float g;
      if (in.lvl >= 0) g = clamp01((sqrtf((float)in.lvl * (1.0f / 200.0f)) - 0.15f) / 0.85f);
      else { float syl = fabsf(sinf(ts * 7.0f)), gate = clamp01(1.5f * sinf(ts * 1.9f) + 0.8f); g = syl * (0.45f + 0.55f * fabsf(sinf(ts * 2.7f + 1.0f))) * gate; }
      { const float lo = 0.35f, W = 0.30f, r = 0.40f;   // soft knee: 1:1 below 0.35, 2.5:1 above 0.65 -> a full-scale peak maps to 0.70
        if (g > lo + W) g = (lo + W) + (r - 1.0f) * W * 0.5f + r * (g - lo - W);
        else if (g > lo) g += (r - 1.0f) * (g - lo) * (g - lo) / (2.0f * W); }
      a.env += (g - a.env) * (1 - expf(-dt / (g > a.env ? 0.035f : 0.11f)));
      a.envS += (a.env - a.envS) * (1 - expf(-dt / 0.30f));
      if (t - a.envHT >= 45) { for (int i = DISPLAY_ENV_N - 1; i > 0; i--) a.envH[i] = a.envH[i - 1]; a.envH[0] = a.env; a.envHT = t; }
      th = 214 + 18 * a.env; tw = 150; tey = -5 * a.env - 16 * a.smileK * fabsf(sinf(ts * 6.5f)); tgx = 5 * sinf(ts * 1.6f) + a.tgx * 0.3f; tgy = a.tgy * 0.3f; eyeT = BY; break; }
#endif
#if DISPLAY_SPEAK_STYLE == 0
      float e = fabsf(sinf(ts * 6.2f)) * 0.6f + fabsf(sinf(ts * 17.1f + 1)) * 0.4f; e *= 0.55f + 0.45f * sinf(ts * 2.1f);
      a.env += (clamp01(e) - a.env) * (1 - expf(-dt / 0.05f));
      th = 190 + 105 * a.env; tw = 150; tey = -16 * a.env; tgx = 6 * sinf(ts * 2.0f); eyeT = BY; break; }
#endif
    case D_MUTED: tw = 172; th = 24; tey = 40; eyeT = RED; break;   // closed eyes + crossed mic
    case D_ERROR: {
      float k = expf(-(float)(t - a.since) / 700.0f); tw = 140; th = 185; tey = 10; tgx = 11 * sinf(ts * 55.0f) * k; eyeT = RED; break; }
    default: break;
  }
#if DISPLAY_SPEAK_STYLE >= 1
  a.smileK += (((st == D_SPEAKING && in.smile) ? 1.0f : 0.0f) - a.smileK) * (1 - expf(-dt / 0.14f));
#endif
  if (!grow) { tw = 40; th = 14; tsep = 24; tey = 512 - EYC; tgx = tgy = 0; }   // collapse into the logo / boot centre
  a.ew.step(tw, 20.0f, 0.5f, dt); a.eh.step(th, 20.0f, 0.5f, dt); a.sep.step(tsep, 14.0f, 0.75f, dt);
  a.gx.step(tgx, 32.0f, 0.85f, dt); a.gy.step(tgy, 32.0f, 0.85f, dt); a.ey.step(tey, 22.0f, 0.55f, dt);
  // cross-fade: logo fades out first, the face (eyes growing out of the logo) follows; and the other way round
  float tf = grow ? 1.0f : 0.0f, tl = (a.logoPhase && a.faceA < 0.25f) ? 1.0f : 0.0f;   // cross-fade in sequence, not at once
  a.faceA += (tf - a.faceA) * (1 - expf(-dt / (tf > a.faceA ? 0.10f : 0.09f)));
  a.logoA += (tl - a.logoA) * (1 - expf(-dt / 0.12f));
  a.extraA += (1.0f - a.extraA) * (1 - expf(-dt / 0.12f));
  float kc = 1 - expf(-dt / 0.14f); a.eyeC = lerpCol(a.eyeC, eyeT, kc);
  Col ringT = BL;
  switch (st) { case D_LISTENING: ringT = BY; break; case D_THINKING: ringT = BO; break; case D_SPEAKING: ringT = BY; break;
    case D_MUTED: case D_ERROR: ringT = RED; break; case D_IDLE: ringT = in.paused ? RED : (in.amb ? BL : BY); break; default: ringT = BW; }
  a.ringC = lerpCol(a.ringC, ringT, kc);
}

static void ringFull(Scene &s, Col c, float level, float w) { s.arc(CX, CX, RIM - w * 0.5f, w, 0, 360, toRgb(c, level)); }

static void buildScene(Scene &s, const Anim &a, const In &in, uint32_t t, const uint8_t *logoA = nullptr, int logoW = 0, int logoH = 0) {
  s.n = 0; s.bg = 0;
  float ts = t * 0.001f;
  bool muted = a.st == D_MUTED;
  uint8_t st = a.st;
  // ---- ring: the LED pattern of the state, quantised so it only redraws when it visibly changes ----
  switch (st) {
    case D_BOOT: ringFull(s, BW, 0.15f, 14); s.arc(CX, CX, RIM - 7, 14, 30.0f * floorf(ts * 10.0f), 80, toRgb(BW, 1.0f)); break;
    case D_IDLE:
      if (in.paused) { bool on = ((t / 640) % 2) == 1; ringFull(s, RED, on ? 0.55f : 0.12f, 16); }
      else if (in.amb) {   // BL breathing, 5.5 s period like ambTarget(); speech captured = full level
        float x = 0.5f * (1.0f - cosf(2.0f * PI_F * (t % 5500) / 5500.0f));
        float lv = in.ambSpeech ? 1.0f : 0.30f + 0.55f * x; lv = floorf(lv * 16.0f + 0.5f) / 16.0f;
        s.arc(CX, CX, RIM - 11, 22, 0, 360, toRgb(a.ringC, lv));
      } else ringFull(s, a.ringC, 0.16f, 12);   // LED is off in plain idle; faint amber rim so the round shape reads
#if DISPLAY_NOSERVER_DOT
      if (in.noServer && ((t / 480) % 2) == 1) s.disc(CX, 62, 20, toRgb(ORANGE));   // 1 orange dot, like LED 0 (off by default: see DISPLAY_NOSERVER_DOT)
#endif
      break;
    case D_LISTENING: {
#if DISPLAY_LISTEN_STYLE == 1   // breathing ring (3.2 s), no comet
      float x = 0.5f * (1.0f - cosf(2.0f * PI_F * (t % 3200) / 3200.0f)); float lv = floorf((0.22f + 0.70f * x) * 12.0f + 0.5f) / 12.0f;
      ringFull(s, BY, lv, 26); break; }
#elif DISPLAY_LISTEN_STYLE == 3   // the ring is the timer: it drains (from the top, clockwise) with the no-speech timeout; full once speech started
      float rem = in.micRem >= 0 ? in.micRem * (1.0f / 255.0f) : 0.5f + 0.5f * sinf(ts * 0.6f); rem = floorf(rem * 96.0f + 0.5f) / 96.0f; if (rem < 0.02f) rem = 0.02f;
      ringFull(s, BY, 0.14f, 26); s.arc(CX, CX, RIM - 13, 26, -90, 360.0f * rem, toRgb(BW)); break; }
#else
      float rot = 18.0f * floorf(ts * 10.0f);
      ringFull(s, BY, 0.10f, 26);
      s.arc(CX, CX, RIM - 13, 26, rot - 72, 36, toRgb(BY, 0.30f));
      s.arc(CX, CX, RIM - 13, 26, rot - 36, 36, toRgb(BY, 0.78f));
      s.arc(CX, CX, RIM - 13, 26, rot, 36, toRgb(BW));
      break; }
#endif
    case D_THINKING: {   // BO pulsing 6..66 of 255 on the LED (period ~2.1 s)
      float v = 0.5f + 0.5f * sinf(ts * 3.0f); float lv = floorf((0.12f + 0.88f * v) * 10.0f + 0.5f) / 10.0f;
      ringFull(s, BO, lv, 28); break; }
    case D_SPEAKING: {   // BY pulsing 40..70 of 255 (period ~1.3 s); styles 1..3: follows the (slow) audio level instead
#if DISPLAY_SPEAK_STYLE >= 1
      float lv = floorf((0.50f + 0.50f * a.envS) * 10.0f + 0.5f) / 10.0f;
#else
      float v = 0.5f + 0.5f * sinf(ts * 5.0f); float lv = floorf((0.57f + 0.43f * v) * 10.0f + 0.5f) / 10.0f;
#endif
      ringFull(s, BY, lv, 30); break; }
    case D_MUTED: { bool dip = ((t / 600) % 4) == 3; ringFull(s, RED, dip ? 0.40f : 0.85f, 40); break; }   // LED: dim red, off 1 slot in 4
    case D_ERROR: { bool on = ((t / 240) % 2) == 1; s.arc(CX, CX, RIM - 17, 34, 0, 360, toRgb(RED, on ? 1.0f : 0.15f), 255, 12, 17.0f / 30.0f); break; }   // LED: red fast blink
  }
  // ---- volume overlay (touch slider): 270 deg arc inside the ring, BY like the LED; knob at the end ----
  if (in.vol >= 0) {
    int q = (in.vol / 2) * 2; float sw = 270.0f * q / 100.0f;
    s.arc(CX, CX, 440, 16, 135, 270, toRgb(BY, 0.20f));
    if (sw >= 1.0f) {
      s.arc(CX, CX, 440, 16, 135, sw, toRgb(BY));
      float an = (135.0f + sw) * PI_F / 180.0f; s.disc(CX + 440 * cosf(an), CX + 440 * sinf(an), 17, toRgb(BW));
    }
  }
  // ---- logo layer ----
  if (logoA && a.logoA > 0.01f) s.bmp(logoA, logoW, logoH, 120, 120, toRgb(LOGO_TINT), alpha8(a.logoA));
  // ---- face layer: solid eyes (no pupils) ----
  float fa = a.faceA;
  if (fa > 0.01f) {
    uint8_t A = alpha8(fa), AX = alpha8(fa * a.extraA);
    uint16_t ec = toRgb(a.eyeC);
    float hdraw = a.eh.x, wdraw = a.ew.x;
    bool closed = st == D_MUTED || (st == D_IDLE && in.paused);
    if (!closed) {
      float bk = a.blinkK * (st == D_THINKING ? 0.6f : 1.0f);
      hdraw *= 1.0f - 0.93f * bk; wdraw *= 1.0f + 0.12f * bk;
    }
    float rr = (st == D_THINKING) ? 0.45f : 1.0f;
    if (hdraw < 10) hdraw = 10;
    float ref = st == D_LISTENING ? 280.0f : (st == D_THINKING ? 118.0f : (st == D_ERROR ? 185.0f : 230.0f));
    if (!closed && st != D_MUTED) { float r = hdraw / ref; if (r > 1.0f) wdraw *= 1.0f - 0.35f * fminf(r - 1.0f, 0.5f); }
    float cy = EYC + a.ey.x + a.gy.x, lx = CX - a.sep.x + a.gx.x, rx = CX + a.sep.x + a.gx.x;
    uint8_t Ae = A; float dyL = 0, dyR = 0;
#if DISPLAY_SPEAK_STYLE >= 1
    if (st == D_SPEAKING) { Ae = alpha8(fa * (1.0f - a.smileK)); if (!Ae) Ae = 1; }   // the happy ^ ^ arcs fade in as the eyes fade out
#endif
#if DISPLAY_LISTEN_STYLE == 3
    if (st == D_LISTENING) { dyL = -12; dyR = 12; }   // head tilt
#endif
    s.rbox(lx, cy + dyL, wdraw, hdraw, ec, Ae, rr); s.rbox(rx, cy + dyR, wdraw, hdraw, ec, Ae, rr);
    // state icons: voice bars, thinking dots, crossed microphone, error brows and "!" (the cues that do not depend on hue)
    if (st == D_LISTENING) {
#if DISPLAY_LISTEN_STYLE == 0
      // microphone (listening, not talking): capsule BW, arc/stem/base BY, small sound arcs pulsing on the sides
      // mic icon (S2 = 210 design units); same centre (~y 733) and stroke/size ratio
      const float mx = CX, my = 725, S2 = 210; uint16_t mc = toRgb(BW), ma = toRgb(BY);
      s.rbox(mx, my - .19f * S2, .36f * S2, .62f * S2, mc, AX);
      s.arc(mx, my + .02f * S2, .33f * S2, .07f * S2, 0, 180, ma, AX);
      s.seg(mx, my + .34f * S2, mx, my + .52f * S2, .07f * S2, ma, AX);
      s.seg(mx - .2f * S2, my + .52f * S2, mx + .2f * S2, my + .52f * S2, .07f * S2, ma, AX);
      for (int sx = -1; sx <= 1; sx += 2) for (int j = 0; j < 2; j++) {
        float lv = floorf((0.35f + 0.65f * (0.5f + 0.5f * sinf(ts * 5.0f - j * 1.2f))) * 8.0f + 0.5f) / 8.0f;
        float rr2 = .52f * S2 + j * .16f * S2, mid = sx > 0 ? 0.0f : 180.0f;
        s.arc(mx, my - .05f * S2, rr2, .055f * S2, mid - 32, 64, toRgb(BY, lv), AX);
      }
#elif DISPLAY_LISTEN_STYLE == 2
      // L2: five soft dots under the eyes that follow the mic level (centre-out, 0/1/2 samples of delay)
      static const int dl[5] = {2, 1, 0, 1, 2};
      for (int i = 0; i < 5; i++) {
        float e = dl[i] == 0 ? a.micE : a.micH[dl[i] - 1];
        uint8_t ax = alpha8(fa * a.extraA * (0.30f + 0.70f * e)); if (!ax) ax = 1;
        s.disc(CX + (i - 2) * 96, 745, 20 + 24 * e, toRgb(BY), ax);
      }
#elif DISPLAY_LISTEN_STYLE == 3
      // L3: ear ripple on the right (3 arcs, brightness = mic level now / 45 ms / 90 ms ago); the timer is the ring (see the ring switch)
      for (int j2 = 0; j2 < 3; j2++) {
        float e = j2 == 0 ? a.micE : a.micH[j2 - 1]; float lv = floorf((0.16f + 0.84f * e) * 10.0f + 0.5f) / 10.0f;
        uint8_t ax = alpha8(fa * a.extraA * lv); if (!ax) ax = 1;
        s.arc(770, 655, 58 + 46 * j2, 16, -40, 80, toRgb(BY), ax);
      }
#endif
    } else if (st == D_THINKING) {
      // back to the three dots (original idea, before the gear). Same positions/sizes as the first version
      // (CX-115, CX, CX+115 at y 745; r 30, 36, 42), but the highlight now travels left -> right smoothly: each dot brightens
      // and grows a little as a raised-cosine wave passes it, one full pass every 1.35 s (the old version stepped every 0.45 s).
      const float CYC = 1.35f, STEP = 0.45f;
      float ph = fmodf(ts, CYC);
      for (int i = 0; i < 3; i++) {
        float d = ph - i * STEP; d -= CYC * floorf(d / CYC + 0.5f);          // time since this dot's peak, wrapped to [-CYC/2, CYC/2)
        float w = fabsf(d) < STEP ? 0.5f + 0.5f * cosf(PI_F * d / STEP) : 0.0f;   // 1 at the peak, 0 at the neighbours
        w = floorf(w * 16.0f + 0.5f) / 16.0f;                                  // 16 levels: steady tiles are not re-pushed
        s.disc(CX - 115 + i * 115, 745, 30 + i * 6 + 8 * w, toRgb(BO, 0.45f + 0.55f * w), AX);
      }
    } else if (st == D_SPEAKING) {
#if DISPLAY_SPEAK_STYLE == 1
      // A: friendly eyes + a mouth that opens with the audio (level soft-kneed, max ~165 high x 210 wide). With smile (emotion tag): happy ^ ^ eyes + smiling arc
      float e = a.env, k = a.smileK, mw = 300 - 130 * e, mh = 36 + 180 * e;   // top edge stays at y 640: the mouth opens downward like a jaw
      uint8_t am = alpha8(fa * a.extraA * (1.0f - k)); if (!am) am = 1;
      s.rbox(CX + a.gx.x * 0.4f, 640 + 0.5f * mh, mw, mh, toRgb(BY), am, 1.0f);
      { float sw = 42 + 50 * e, mx0 = CX + a.gx.x * 0.4f, my0 = 560, RS = 190; uint8_t as = alpha8(fa * a.extraA * k); if (!as) as = 1;
        s.arc(mx0, my0, RS, sw, 30, 120, toRgb(BY), as);
        for (int sd = 0; sd < 2; sd++) { float an = (sd ? 150.0f : 30.0f) * PI_F / 180.0f; s.disc(mx0 + RS * cosf(an), my0 + RS * sinf(an), sw * 0.5f, toRgb(BY), as); }
        uint8_t ae = alpha8(fa * a.extraA * k); if (!ae) ae = 1;
        for (int sd = -1; sd <= 1; sd += 2) { float ex = CX + sd * a.sep.x + a.gx.x, ey2 = cy + 52;   // happy eye: upper arc 200..340 deg + round caps
          s.arc(ex, ey2, 84, 52, 200, 140, ec, ae);
          for (int cp = 0; cp < 2; cp++) { float an = (cp ? 340.0f : 200.0f) * PI_F / 180.0f; s.disc(ex + 84 * cosf(an), ey2 + 84 * sinf(an), 26, ec, ae); } } }
#elif DISPLAY_SPEAK_STYLE == 2
      // B: five rounded bars, loudness wave travelling out from the centre bar (history delay 0 / 1 / 2 samples), soft outer bars
      static const float shape[5] = {0.62f, 0.86f, 1.0f, 0.86f, 0.62f}, al[5] = {0.55f, 0.80f, 1.0f, 0.80f, 0.55f}; static const int dl[5] = {2, 1, 0, 1, 2};
      for (int i = 0; i < 5; i++) {
        float e = dl[i] == 0 ? a.env : a.envH[dl[i] - 1];
        float h = 64 + 250 * clamp01(e) * shape[i];
        uint8_t ax = alpha8(fa * a.extraA * al[i]); if (!ax) ax = 1;
        s.rbox(CX + (i - 2) * 100, 748, 64, h, toRgb(BY), ax, 1.0f);
      }
#elif DISPLAY_SPEAK_STYLE == 3
      // C: a small speaker dot under the eyes + 3 ripples fanning downward; each ripple is as bright as the loudness was when it was emitted
      s.disc(CX, 640, 40 + 32 * a.env, toRgb(BY), AX > 0 ? AX : 1);
      for (int i = 0; i < 3; i++) {
        float p = fmodf(ts * 0.85f + i * (1.0f / 3.0f), 1.0f);
        int idx = (int)(p / 0.85f / 0.045f); if (idx >= DISPLAY_ENV_N) idx = DISPLAY_ENV_N - 1;
        float strength = clamp01(a.envH[idx]); float lv = 0.22f + 0.78f * sqrtf(strength);
        float al2 = powf(1.0f - p, 0.9f) * lv; al2 = floorf(al2 * 12.0f + 0.5f) / 12.0f;
        uint8_t ax = alpha8(fa * a.extraA * al2); if (!ax) ax = 1;
        s.arc(CX, 640, 96 + p * 240, 28 - 10 * p, 20, 140, toRgb(BY), ax);
      }
#else
      static const float hs[9] = {50, 100, 170, 110, 190, 100, 140, 64, 44};
      for (int i = 0; i < 9; i++) { float h = hs[i] * (0.35f + 0.65f * fabsf(sinf(ts * 7.5f + i * 0.9f))) * (0.5f + 0.5f * a.env + 0.25f); if (h < 40) h = 40; s.rbox(CX - 4 * 72 + i * 72, 745, 40, h, toRgb(BY), AX); }
#endif
    } else if (muted) {
      const float mx = CX, my = 700, S2 = 330; uint16_t rc = toRgb(RED, 0.85f);
      s.rbox(mx, my - .19f * S2, .36f * S2, .62f * S2, rc, AX);
      s.arc(mx, my + .02f * S2, .33f * S2, .07f * S2, 0, 180, rc, AX);
      s.seg(mx, my + .34f * S2, mx, my + .52f * S2, .07f * S2, rc, AX);
      s.seg(mx - .2f * S2, my + .52f * S2, mx + .2f * S2, my + .52f * S2, .07f * S2, rc, AX);
      s.seg(mx - .5f * S2, my - .52f * S2, mx + .5f * S2, my + .56f * S2, .2f * S2, 0, AX);
      s.seg(mx - .5f * S2, my - .52f * S2, mx + .5f * S2, my + .56f * S2, .09f * S2, rc, AX);
    } else if (st == D_ERROR) {
      for (int sx = -1; sx <= 1; sx += 2) s.seg(CX + sx * a.sep.x + a.gx.x - sx * 90, cy - 190, CX + sx * a.sep.x + a.gx.x + sx * 90, cy - 100, 30, ec, AX);   // worried brows: inner end higher
      s.tri(CX, 600, CX - 140, 820, CX + 140, 820, toRgb(RED), AX);
      s.rbox(CX, 715, 28, 90, 0, AX); s.disc(CX, 793, 15, 0, AX);
    }
  }
}

}  // namespace facedsp
