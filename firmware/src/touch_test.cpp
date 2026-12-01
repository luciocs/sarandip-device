// SPDX-License-Identifier: Apache-2.0
// Touch-test helper: ESP-IDF touch_pad on GPIO14 / TOUCH14, 20 Hz, slow baseline, serial log.
#include "touch_test.h"
#include "driver/touch_sensor_legacy.h"

#if TOUCH_TEST_GPIO != 14
#error "This probe is wired to GPIO14 (TOUCH14)"
#endif

#define TOUCH_CH               TOUCH_PAD_NUM14
#define TOUCH_HZ               20
#define TOUCH_ENTER_PCT         8.0f  // easy to retune; larger copper later
#define TOUCH_PEAK_RELEASE     0.50f  // release when |delta| falls below 50% of the press peak
#define TOUCH_SLOPE_PTS        12.0f  // or a drop of this many points over ~100 ms
#define TOUCH_SLOPE_LAG        2      // samples back = 100 ms at 20 Hz
#define TOUCH_RELEASE_CONFIRM  2      // 100 ms
#define TOUCH_SUSTAIN          3      // 150 ms to enter
#define TOUCH_REPRESS_PTS       TOUCH_ENTER_PCT  // new press during the tail, same scale as enter
#define TOUCH_REPRESS_SUSTAIN  3
#define TOUCH_SETTLE_PCT       3.0f   // "truly settled" for baseline updates
#define TOUCH_SETTLE_SAMPLES   6      // 300 ms near 0%
#define TOUCH_WARMUP           20
#define TOUCH_PULSE_FRAMES     16
#define BASELINE_ALPHA         0.02f
#define TOUCH_HIST             4

volatile uint16_t ledTouchPulse = 0;

static volatile bool gOk = false;
static volatile bool gTouched = false;
static volatile uint32_t gRaw = 0;
static volatile uint32_t gBase = 0;
static volatile float gDelta = 0;

volatile bool touchListenReq = false;
volatile bool touchBargeListen = false;
volatile bool touchStopPlay = false;
volatile bool touchLoopReady = false;

enum TouchSt { TS_IDLE, TS_PRESS, TS_SETTLE };

static void armPress(bool &touched, TouchSt &st, int &sign, float &peak, float &trough,
                     int &above, int &relN, int &repN, int &setN, float delta) {
  sign = (delta >= 0) ? 1 : -1;
  peak = fabsf(delta);
  trough = peak;
  touched = true;
  st = TS_PRESS;
  above = relN = repN = setN = 0;
  touchHandlePress();
}

static void touchTask(void *) {
  uint32_t acc = 0;
  int warm = 0, above = 0, relN = 0, repN = 0, setN = 0;
  float baseline = 0, peak = 0, trough = 0;
  float hist[TOUCH_HIST] = {};
  int histN = 0, sign = 1;
  bool touched = false;
  TouchSt st = TS_IDLE, lastSt = TS_IDLE;
  vTaskDelay(pdMS_TO_TICKS(80));
  for (;;) {
    uint32_t raw = 0;
    if (touch_pad_read_raw_data(TOUCH_CH, &raw) != ESP_OK) {
      Serial.println("[touch] raw=err baseline=0 delta=+0.0% touched=no state=err");
      vTaskDelay(pdMS_TO_TICKS(1000 / TOUCH_HZ));
      continue;
    }
    if (warm < TOUCH_WARMUP) {
      acc += raw;
      warm++;
      baseline = (float)acc / (float)warm;
      gRaw = raw;
      gBase = (uint32_t)(baseline + 0.5f);
      gDelta = 0;
      gTouched = false;
      if (warm == 1 || warm == TOUCH_WARMUP)
        Serial.printf("[touch] raw=%u baseline=%.0f delta=+0.0%% touched=no state=warmup (%d/%d)\n",
                      (unsigned)raw, (double)baseline, warm, TOUCH_WARMUP);
      if (warm == TOUCH_WARMUP) Serial.printf("[touch] baseline ready %.0f\n", (double)baseline);
      vTaskDelay(pdMS_TO_TICKS(1000 / TOUCH_HZ));
      continue;
    }
    if (baseline < 1.0f) baseline = 1.0f;
    float delta = 100.0f * ((float)raw - baseline) / baseline;
    float ad = fabsf(delta);
    float d100 = (histN > TOUCH_SLOPE_LAG) ? hist[TOUCH_SLOPE_LAG - 1] : delta;
    float mag = delta * (float)sign;

    if (st == TS_IDLE) {
      if (ad >= TOUCH_ENTER_PCT) {
        if (++above >= TOUCH_SUSTAIN) armPress(touched, st, sign, peak, trough, above, relN, repN, setN, delta);
      } else {
        above = 0;
      }
      // Baseline only once the tail has really died; do not follow residual charge.
      if (!touched && ad <= TOUCH_SETTLE_PCT) baseline += BASELINE_ALPHA * ((float)raw - baseline);
    } else if (st == TS_PRESS) {
      if (mag > peak) peak = mag;
      float drop100 = (d100 - delta) * (float)sign;  // >0 when falling in the press direction
      bool byPeak = (peak > 0.0f) && (mag <= peak * TOUCH_PEAK_RELEASE);
      bool bySlope = (histN > TOUCH_SLOPE_LAG) && (drop100 >= TOUCH_SLOPE_PTS);
      if (byPeak || bySlope) {
        if (++relN >= TOUCH_RELEASE_CONFIRM) {
          touched = false;
          st = TS_SETTLE;
          trough = mag;
          relN = repN = setN = 0;
        }
      } else {
        relN = 0;
      }
    } else {  // TS_SETTLE: released, tail still decaying; baseline stays frozen
      if (mag < trough) trough = mag;
      if (ad <= TOUCH_SETTLE_PCT) {
        if (++setN >= TOUCH_SETTLE_SAMPLES) {
          st = TS_IDLE;
          setN = repN = above = 0;
          peak = 0;
        }
      } else {
        setN = 0;
      }
      // A new press during the 1-2 s tail: sharp rise from the post-release trough.
      float rise = mag - trough;
      if (rise >= TOUCH_REPRESS_PTS) {
        if (++repN >= TOUCH_REPRESS_SUSTAIN) armPress(touched, st, sign, peak, trough, above, relN, repN, setN, delta);
      } else {
        repN = 0;
      }
    }

    for (int i = TOUCH_HIST - 1; i > 0; --i) hist[i] = hist[i - 1];
    hist[0] = delta;
    if (histN < TOUCH_HIST) histN++;

    gRaw = raw;
    gBase = (uint32_t)(baseline + 0.5f);
    gDelta = delta;
    gTouched = touched;
    const char *stName = (st == TS_PRESS) ? "press" : (st == TS_SETTLE) ? "settle" : "idle";
    if (st != lastSt) {
      Serial.printf("[touch] raw=%u baseline=%.0f delta=%+.1f%% touched=%s state=%s peak=%+.1f%%\n",
                    (unsigned)raw, (double)baseline, (double)delta, touched ? "yes" : "no",
                    stName, (double)(peak * (float)sign));
      lastSt = st;
    }
    touchPollSerialIfSetup();
    vTaskDelay(pdMS_TO_TICKS(1000 / TOUCH_HZ));
  }
}

void touchTestSetup() {
  if (touch_pad_init() != ESP_OK) {
    Serial.println("[touch] init failed");
    return;
  }
  touch_pad_set_fsm_mode(TOUCH_FSM_MODE_TIMER);
  touch_pad_set_voltage(TOUCH_HVOLT_2V7, TOUCH_LVOLT_0V5, TOUCH_HVOLT_ATTEN_0V5);
  touch_pad_set_charge_discharge_times(500);
  touch_pad_denoise_t denoise = {};
  denoise.grade = TOUCH_PAD_DENOISE_BIT4;
  denoise.cap_level = TOUCH_PAD_DENOISE_CAP_L4;
  touch_pad_denoise_set_config(&denoise);
  touch_pad_denoise_enable();
  if (touch_pad_config(TOUCH_CH) != ESP_OK) {
    Serial.println("[touch] config TOUCH14 failed");
    return;
  }
  if (touch_pad_fsm_start() != ESP_OK) {
    Serial.println("[touch] fsm_start failed");
    return;
  }
  gOk = true;
  Serial.println("[touch] TOUCH14 (GPIO14) 20 Hz, enter 8%, release at 50% of peak or -12pt/100ms; press starts listen / barges speech, muted ignored");
  xTaskCreatePinnedToCore(touchTask, "touch", 3072, NULL, 1, NULL, 0);
}

String touchStatusJson() {
  char b[192];
  snprintf(b, sizeof b,
           ",\"touch\":{\"gpio\":%d,\"pad\":14,\"ok\":%s,\"raw\":%u,\"baseline\":%u,\"delta_pct\":%.1f,\"touched\":%s}",
           TOUCH_TEST_GPIO, gOk ? "true" : "false", (unsigned)gRaw, (unsigned)gBase,
           (double)gDelta, gTouched ? "true" : "false");
  return String(b);
}
