// SPDX-License-Identifier: Apache-2.0
// Host test and preview renderer. Runs the SAME animStep/buildScene/diffMask/renderRect code as the device and writes
//   frames.rgb (240x240x3 per frame, the screen as the panel would show it: updated only through the dirty tiles)
//   frames.txt (state faceA logoA pushedPixels per frame)
// Build: c++ -std=c++17 -O2 -DDISPLAY_IDLE_ALT_MIN_MS=3500 -DDISPLAY_IDLE_ALT_MAX_MS=7000 -Iinclude -Iinclude/private tools/face_host_test.cpp -o /tmp/dsp
#include <cstdio>
#include <string>
#include <vector>
#include <chrono>
#include <cstdlib>
#include "face_render.h"
#if __has_include("private/display_logo.h")
#include "private/display_logo.h"
#define HAVE_LOGO 1
#endif
using namespace facedsp;
static uint16_t screen[W * H];   // what the panel currently shows
static void toRgb24(uint8_t *dst) {
  for (int i = 0; i < W * H; i++) { uint16_t v = screen[i]; dst[3*i] = ((v >> 11) & 31) * 255 / 31; dst[3*i+1] = ((v >> 5) & 63) * 255 / 63; dst[3*i+2] = (v & 31) * 255 / 31; }
}
// push the dirty tiles exactly like the device does (rect runs per tile row, strips of <= W*STRIP pixels)
static int pushMask(const Scene &sc, uint64_t mask) {
  static uint16_t buf[W * STRIP]; int pixels = 0;
  for (int ty = 0; ty < TILES; ty++) {
    int tx = 0;
    while (tx < TILES) {
      if (!((mask >> (ty * TILES + tx)) & 1)) { tx++; continue; }
      int tx1 = tx; while (tx1 < TILES && ((mask >> (ty * TILES + tx1)) & 1)) tx1++;
      int rx = tx * TILE, rw = (tx1 - tx) * TILE, ry = ty * TILE, rows = W * STRIP / rw; if (rows > TILE) rows = TILE;
      for (int y = ry; y < ry + TILE; y += rows) {
        int rh = (y + rows > ry + TILE) ? ry + TILE - y : rows;
        renderRect(sc, buf, rx, y, rw, rh);
        for (int j = 0; j < rh; j++) for (int i = 0; i < rw; i++) { int X = rx + i, Y = y + j; if (X < W && Y < H) screen[Y * W + X] = buf[j * rw + i]; }
        pixels += rw * rh;
      }
      tx = tx1;
    }
  }
  return pixels;
}
int main(int argc, char **argv) {
  std::string out = argc > 1 ? argv[1] : ".";
  FILE *fr = fopen((out + "/frames.rgb").c_str(), "wb"), *ft = fopen((out + "/frames.txt").c_str(), "w");
  const uint8_t *lg = nullptr; int lw = 0, lh = 0;
#ifdef HAVE_LOGO
  lg = DISPLAY_LOGO_ALPHA; lw = DISPLAY_LOGO_W; lh = DISPLAY_LOGO_H;
#endif
  Anim an; Scene A, B; Scene *cur = &A, *drawn = &B; bool have = false;
  In in; in.state = D_BOOT; in.muteSwitch = false;
  const uint32_t DT = 50;   // 20 fps
  uint32_t t = 0; static uint8_t rgb24[W * H * 3];
  enum Phase { P_BOOT, P_IDLE, P_LISTEN, P_THINK, P_SPEAK, P_IDLE2, P_MUTE, P_ERR, P_IDLE3, P_END } ph = P_BOOT; uint32_t phT = 0;
  const char *names[] = {"boot", "idle", "listening", "thinking", "speaking", "idle", "muted", "error", "idle", "end"};
  long totalPix[10] = {0}, frames[10] = {0}, pushedFrames[10] = {0}; double renderMs = 0; long renderN = 0; int maxPix = 0;
  double maxErr = 0;
  while (ph != P_END) {
    uint32_t el = t - phT;
    switch (ph) {
      case P_BOOT: if (el > 1500) { ph = P_IDLE; phT = t; in.state = D_IDLE; in.amb = true; } break;
      case P_IDLE: if (el > 30000 && an.logoPhase && an.logoA > 0.99f) { ph = P_LISTEN; phT = t; in.state = D_LISTENING; } break;   // leave from the logo to show logo -> face on a wake
      case P_LISTEN: if (el > 6000) { ph = P_THINK; phT = t; in.state = D_THINKING; } break;
      case P_THINK: if (el > 6000) { ph = P_SPEAK; phT = t; in.state = D_SPEAKING; } break;
      case P_SPEAK: if (el > 7000) { ph = P_IDLE2; phT = t; in.state = D_IDLE; } break;
      case P_IDLE2: if (el > 5000) { ph = P_MUTE; phT = t; in.state = D_MUTED; in.muteSwitch = true; } break;
      case P_MUTE: if (el > 5000) { ph = P_ERR; phT = t; in.state = D_ERROR; in.muteSwitch = false; } break;
      case P_ERR: if (el > 5000) { ph = P_IDLE3; phT = t; in.state = D_IDLE; } break;
      case P_IDLE3: if (el > 3500) ph = P_END; break;
      default: break;
    }
    in.noServer = getenv("DISPLAY_PREVIEW_NOSERVER") && (ph == P_IDLE || ph == P_IDLE2 || ph == P_IDLE3);   // DISPLAY_PREVIEW_NOSERVER=1: simulate the 401 / server-unreachable flag during idle (regression check for the orange dot)
    in.mic = -1; in.micRem = -1; in.smile = false;
    if (ph == P_LISTEN) {   // simulated question: silence 1.6 s (timer drains over a 5 s no-speech window), then 2.4 s of speech, then a pause
      float tt = el * 0.001f; bool sp = tt >= 1.6f && tt < 4.0f;
      float w = tt - 1.6f; float sh = sp ? fabsf(sinf(w * 9.0f)) * (0.55f + 0.45f * fabsf(sinf(w * 2.3f + 1.0f))) : 0.03f * fabsf(sinf(tt * 5.0f));
      in.mic = (int16_t)(235 * sh); in.micRem = (int16_t)(tt < 1.6f ? 255 * (1.0f - tt / 5.0f) : 255);
    }
    if (ph == P_SPEAK && getenv("DISPLAY_PREVIEW_SMILE") && el >= 2500 && el < 6000) in.smile = true;
    in.lvl = -1;
    if (ph == P_SPEAK) {   // simulated reply: words of 2-4 syllables, short gaps; level 0..255 like the RMS of the reply PCM
      float tt = el * 0.001f; uint32_t w = (uint32_t)(tt / 0.62f); float u = tt - w * 0.62f; uint32_t hsh = w * 2654435761u + 12345u;
      int syl = 2 + (hsh >> 7) % 3; float per = 0.46f / syl, sp = fmodf(u, per) / per; int si = (int)(u / per);
      float amp = 0.55f + 0.45f * (float)((hsh >> (3 + si)) & 7) / 7.0f;
      float shape = u < 0.46f ? sinf(sp * 3.14159f) : 0.0f; shape = shape < 0 ? 0 : shape;
      in.lvl = (int16_t)(8 + 215 * amp * shape * (0.8f + 0.2f * sinf(tt * 31.0f)));
    }
    in.vol = (ph == P_SPEAK && el >= 1000 && el < 2800) ? (int16_t)(40 + (el - 1000) * 40 / 1800) : (int16_t)-1;   // touch slider: volume overlay 40 -> 80 for 1.8 s
    auto t0 = std::chrono::steady_clock::now();
    animStep(an, in, t, lg != nullptr, 7);
    buildScene(*cur, an, in, t, lg, lw, lh);
    uint64_t m = have ? diffMask(*drawn, *cur) : validTiles();
    int pix = 0;
    if (m) { pix = pushMask(*cur, m); Scene *tmp = drawn; drawn = cur; cur = tmp; have = true; }
    renderMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); renderN++;
    if (pix > maxPix) maxPix = pix;
    // check: the incrementally updated screen must equal a full render of the last drawn scene
    if (t % 1000 == 0) {
      static uint16_t full[W * H]; renderRect(*drawn, full, 0, 0, W, H);
      for (int i = 0; i < W * H; i++) { int dx = (full[i] >> 11) - (screen[i] >> 11); if (dx < 0) dx = -dx; if (dx > maxErr) maxErr = dx; }
    }
    int pi = (int)ph; totalPix[pi] += pix; frames[pi]++; if (pix) pushedFrames[pi]++;
    toRgb24(rgb24); fwrite(rgb24, 1, sizeof rgb24, fr);
    fprintf(ft, "%s %.2f %.2f %d\n", names[pi], an.faceA, an.logoA, pix);
    t += DT;
  }
  fclose(fr); fclose(ft);
  printf("frames=%ld  host ms/frame (anim+scene+diff+render of dirty tiles)=%.3f  worst frame=%d px  max 5-bit error vs full render=%.0f\n", renderN, renderMs / renderN, maxPix, maxErr);
  for (int i = 0; i < 9; i++) if (frames[i]) printf("%-10s phase %d: %ld frames, pushed in %ld, avg %ld px/frame (%.0f%% of a full frame)\n", names[i], i, frames[i], pushedFrames[i], totalPix[i] / frames[i], 100.0 * totalPix[i] / frames[i] / (W * H));
  return 0;
}
