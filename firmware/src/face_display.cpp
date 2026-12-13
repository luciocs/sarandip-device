// SPDX-License-Identifier: Apache-2.0
// Round-display face driver: GC9A01 over SPI3 via LovyanGFX, drawn by one task on core 0 at priority 1 (like ledTask).
// Audio (mic task and spk task on core 1, I2S DMA) is never touched. No frame buffer: the animated faces (face_render.h)
// are compared with the last drawn scene, and only the 30x30 tiles that changed are rendered into two 5.6 KB internal DMA
// buffers and pushed by DMA. Static faces cost nothing; frames are capped at DISPLAY_FPS (default 20).
#ifdef SARANDIP_DISPLAY
#include <Arduino.h>
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "touch_panel.h"
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "face_display.h"
#include "face_render.h"
#if defined(SARANDIP_DISPLAY_IDLE_LOGO) && __has_include("private/display_logo.h")
#include "private/display_logo.h"
#define DISPLAY_HAVE_LOGO 1
#endif

// ---- pins (see docs/display-gc9a01.md for why these) ----
#ifndef DISPLAY_TFT_SCLK
#define DISPLAY_TFT_SCLK 18   // module pin "SCL"
#endif
#ifndef DISPLAY_TFT_MOSI
#define DISPLAY_TFT_MOSI 17   // module pin "SDA"
#endif
#ifndef DISPLAY_TFT_DC
#define DISPLAY_TFT_DC 16
#endif
#ifndef DISPLAY_TFT_CS
#define DISPLAY_TFT_CS 15
#endif
#ifndef DISPLAY_TFT_RST
#define DISPLAY_TFT_RST 21
#endif
#ifndef DISPLAY_TFT_BL
#define DISPLAY_TFT_BL -1     // common 7-pin 1.28" modules have no BL pin (always on). Set 38 if a module with BL is wired.
#endif
#ifndef DISPLAY_TFT_SPI_HZ
#define DISPLAY_TFT_SPI_HZ 27000000   // conservative: the mics are a few cm away. 40 MHz also works with this panel.
#endif
#ifndef DISPLAY_TFT_INVERT
#define DISPLAY_TFT_INVERT 1          // GC9A01 IPS modules normally need colour inversion; if colours look negative set 0
#endif
#ifndef DISPLAY_TFT_BGR
#define DISPLAY_TFT_BGR 0             // if red and blue are swapped set 1
#endif
#ifndef DISPLAY_TFT_ROTATION
#define DISPLAY_TFT_ROTATION 2        // 0..3 (each step = 90 deg clockwise). Default 2 = 180 deg: the reference case mounts the screen with the pin tab towards the touch pad
#endif
#ifndef DISPLAY_FPS
#define DISPLAY_FPS 20
#endif

class LGFX_Face : public lgfx::LGFX_Device {
  lgfx::Panel_GC9A01 _panel;
  lgfx::Bus_SPI _bus;
  lgfx::Light_PWM _light;
 public:
  LGFX_Face() {
    { auto c = _bus.config();
      c.spi_host = SPI3_HOST; c.spi_mode = 0; c.freq_write = DISPLAY_TFT_SPI_HZ; c.freq_read = 0;
      c.spi_3wire = true; c.use_lock = true; c.dma_channel = SPI_DMA_CH_AUTO;
      c.pin_sclk = DISPLAY_TFT_SCLK; c.pin_mosi = DISPLAY_TFT_MOSI; c.pin_miso = -1; c.pin_dc = DISPLAY_TFT_DC;
      _bus.config(c); _panel.setBus(&_bus); }
    { auto c = _panel.config();
      c.pin_cs = DISPLAY_TFT_CS; c.pin_rst = DISPLAY_TFT_RST; c.pin_busy = -1;
      c.panel_width = 240; c.panel_height = 240; c.memory_width = 240; c.memory_height = 240; c.offset_x = 0; c.offset_y = 0;
      c.readable = false; c.invert = DISPLAY_TFT_INVERT; c.rgb_order = DISPLAY_TFT_BGR; c.dlen_16bit = false; c.bus_shared = false;
      _panel.config(c); }
#if DISPLAY_TFT_BL >= 0
    { auto c = _light.config(); c.pin_bl = DISPLAY_TFT_BL; c.invert = false; c.freq = 12000; c.pwm_channel = 7; _light.config(c); _panel.setLight(&_light); }
#endif
    setPanel(&_panel);
  }
};

static volatile uint32_t g_in = 0;      // bit 0-3 state, 4 paused, 5 amb, 6 ambSpeech, 7 noServer
static volatile uint8_t g_demo = 0;     // 0 = live
static int g_pinMute = -1;

void displayPost(uint8_t state, bool paused, bool amb, bool ambSpeech, bool noServer) {
  g_in = (uint32_t)(state & 15) | (paused ? 16u : 0) | (amb ? 32u : 0) | (ambSpeech ? 64u : 0) | (noServer ? 128u : 0);
}
// playback level samples from writeSpk (spk task, core 1) -> display task (core 0). Lock-free ring of 16 (t, level);
// the display reads the level as of "now - lag" because writeSpk runs ahead of the speaker by the I2S DMA depth (~100-160 ms).
#ifndef DISPLAY_SPEAK_LVL_LAG_MS
#define DISPLAY_SPEAK_LVL_LAG_MS 120
#endif
static volatile uint32_t g_lqT[16]; static volatile uint8_t g_lqV[16]; static volatile uint8_t g_lqH = 0;
void displaySpkLevel(uint8_t v) { uint8_t h = (uint8_t)((g_lqH + 1) & 15); g_lqT[h] = millis(); g_lqV[h] = v; g_lqH = h; }
static int spkLevelAt(uint32_t now) {
  uint32_t target = now - DISPLAY_SPEAK_LVL_LAG_MS; uint8_t h = g_lqH;
  for (int k = 0; k < 16; k++) { uint8_t i = (uint8_t)((h - k) & 15); uint32_t t = g_lqT[i]; if (!t) break;
    int32_t d = (int32_t)(target - t); if (d >= 0) return d < 120 ? g_lqV[i] : 0; }
  return 0;
}
// smile request (pending until the face is speaking, then lasts ms) and listening mic info
static volatile uint16_t g_smilePend = 0; static volatile bool g_smileSticky = false; static volatile uint32_t g_smileReqT = 0, g_smileUntil = 0;
void displaySmile(uint16_t ms, bool sticky) { g_smileSticky = sticky; g_smileReqT = millis(); g_smilePend = ms ? ms : 1; }
static volatile uint8_t g_micV = 0, g_micRem = 255; static volatile uint32_t g_micT = 0;
void displayMicLevel(uint8_t lvl, uint8_t rem) { g_micV = lvl; g_micRem = rem; g_micT = millis(); }
static volatile int g_volV = 0; static volatile uint32_t g_volUntil = 0;
void displayVolume(int v) { if (v < 0) { g_volUntil = 0; return; }   // < 0: hide the overlay now (hold cancelled)
  g_volV = v; g_volUntil = millis() + 1400; if (!g_volUntil) g_volUntil = 1; }
void displayDemoNext() { g_demo = (uint8_t)((g_demo + 1) % 15); }   // 1..14 = faces (13 = volume overlay, 14 = speaking smile), 0 = live

static facedsp::In demoInput(uint8_t i) {   // 1..12
  using namespace facedsp;
  In in; in.muteSwitch = true;
  switch (i) {
    case 1: in.state = D_BOOT; break;
    case 2: in.state = D_IDLE; break;
    case 3: in.state = D_IDLE; in.amb = true; break;
    case 4: in.state = D_IDLE; in.amb = true; in.ambSpeech = true; break;
    case 5: in.state = D_IDLE; in.paused = true; break;
    case 6: in.state = D_IDLE; in.noServer = true; break;
    case 7: in.state = D_LISTENING; break;
    case 8: in.state = D_THINKING; break;
    case 9: in.state = D_SPEAKING; break;
    case 10: in.state = D_MUTED; break;
    case 11: in.state = D_ERROR; break;
    case 13: in.state = D_SPEAKING; in.vol = 65; break;
    case 14: in.state = D_SPEAKING; in.smile = true; break;
    default: in.state = D_IDLE; in.amb = true; break;
  }
  return in;
}

static void displayTask(void *) {
  using namespace facedsp;
  static LGFX_Face tft;
  tft.init();
  tft.setRotation(DISPLAY_TFT_ROTATION);
  tft.fillScreen(0);
#if DISPLAY_TFT_BL >= 0
  tft.setBrightness(160);
#endif
  uint16_t *buf[2];
  for (int i = 0; i < 2; i++) buf[i] = (uint16_t *)heap_caps_malloc(W * STRIP * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!buf[0] || !buf[1]) { Serial.println("[disp] no DMA strip buffers, display off"); vTaskDelete(NULL); return; }
  static Scene sceneA, sceneB;
  Scene *cur = &sceneA, *drawn = &sceneB; bool have = false;
  static Anim anim;
  const uint8_t *logo = nullptr; int logoW = 0, logoH = 0;
#ifdef DISPLAY_HAVE_LOGO
  logo = DISPLAY_LOGO_ALPHA; logoW = DISPLAY_LOGO_W; logoH = DISPLAY_LOGO_H;
#endif
  Serial.printf("[disp] GC9A01 240x240 ready, SPI3 %u MHz, %d fps max, DMA strips 2x%u B, idle %s (alternates every %u-%u s)\n",
                (unsigned)(DISPLAY_TFT_SPI_HZ / 1000000), DISPLAY_FPS, (unsigned)(W * STRIP * 2), logo ? "logo<->face" : "face only",
                (unsigned)(DISPLAY_IDLE_ALT_MIN_MS / 1000), (unsigned)(DISPLAY_IDLE_ALT_MAX_MS / 1000));
  uint32_t lastFrame = 0;
  const uint32_t gap = 1000 / DISPLAY_FPS;
  for (;;) {
    uint32_t now = millis();
    if (have && now - lastFrame < gap) { vTaskDelay(pdMS_TO_TICKS(4)); continue; }
    lastFrame = now;
    In in;
    if (g_demo) in = demoInput(g_demo);
    else {
      uint32_t v = g_in;
      in.state = v & 15; in.paused = v & 16; in.amb = v & 32; in.ambSpeech = v & 64; in.noServer = v & 128;
      { uint16_t pm = g_smilePend;   // smile: wait for the speaking face, then run for pm ms; a non-sticky request dies when the turn ends without speech
        if (pm && in.state == facedsp::D_SPEAKING) { g_smileUntil = now + pm; if (!g_smileUntil) g_smileUntil = 1; g_smilePend = 0; }
        else if (pm && ((!g_smileSticky && (in.state == facedsp::D_IDLE || in.state == facedsp::D_LISTENING || in.state == facedsp::D_ERROR || in.state == facedsp::D_MUTED)) || now - g_smileReqT > (g_smileSticky ? 120000u : 30000u))) g_smilePend = 0;
        uint32_t su = g_smileUntil; in.smile = su && (int32_t)(su - now) > 0;
        bool fresh = (uint32_t)(now - g_micT) < 300; in.mic = fresh ? g_micV : 0; in.micRem = fresh ? g_micRem : 255; }
      in.lvl = (int16_t)spkLevelAt(now);   // 0 when no reply audio is flowing (the demo faces keep -1 = procedural)
      in.muteSwitch = (g_pinMute >= 0 && digitalRead(g_pinMute) == LOW) || touchSoftMuted();   // the mute face needs the real switch (or the firmware touch mute: both really stop the mic)
    }
    { uint32_t u = g_volUntil; if (u && (int32_t)(u - now) > 0) in.vol = g_volV; }
    animStep(anim, in, now, logo != nullptr, esp_random());
    buildScene(*cur, anim, in, now, logo, logoW, logoH);
    uint64_t mask = have ? diffMask(*drawn, *cur) : validTiles();
    if (mask) {
      int seq = 0;
      tft.startWrite();
      for (int ty = 0; ty < TILES; ty++) {
        int tx = 0;
        while (tx < TILES) {
          if (!((mask >> (ty * TILES + tx)) & 1)) { tx++; continue; }
          int tx1 = tx; while (tx1 < TILES && ((mask >> (ty * TILES + tx1)) & 1)) tx1++;
          int rx = tx * TILE, rw = (tx1 - tx) * TILE, ry = ty * TILE, rows = W * STRIP / rw; if (rows > TILE) rows = TILE;
          for (int y = ry; y < ry + TILE; y += rows) {
            int rh = (y + rows > ry + TILE) ? ry + TILE - y : rows;
            uint16_t *b = buf[seq++ & 1];   // strip n-1 may still be in flight on DMA; strip n-2 is done
            renderRect(*cur, b, rx, y, rw, rh);
            for (int i = 0; i < rw * rh; i++) b[i] = (uint16_t)((b[i] >> 8) | (b[i] << 8));   // panel wants big-endian RGB565
            tft.pushImageDMA(rx, y, rw, rh, (const lgfx::swap565_t *)b);
          }
          tx = tx1;
        }
      }
      tft.waitDMA();
      tft.endWrite();
      Scene *t = drawn; drawn = cur; cur = t; have = true;
    }
    vTaskDelay(pdMS_TO_TICKS(4));
  }
}

void displayBegin(int pinMuteSwitch) {
  g_pinMute = pinMuteSwitch;
  xTaskCreatePinnedToCore(displayTask, "disp", 5120, NULL, 1, NULL, 0);
}
#endif  // SARANDIP_DISPLAY
