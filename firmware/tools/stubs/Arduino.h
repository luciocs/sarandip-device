// SPDX-License-Identifier: Apache-2.0
// Host stub of the few Arduino/FreeRTOS calls src/touch_panel.cpp uses (tools/touch_host_test.cpp).
#pragma once
#include <cstdio>
#include <cstdint>
#include <cstdarg>
#include <cmath>
#define LOW 0
#define HIGH 1
struct HostEnd { };
extern uint32_t g_now; extern int g_swLevel;
inline uint32_t millis() { return g_now; }
inline int digitalRead(int) { return g_swLevel; }
struct HostSerial {
  void printf(const char *f, ...) { va_list a; va_start(a, f); std::printf("%7u ms  ", g_now); std::vprintf(f, a); va_end(a); }
  void println(const char *s) { std::printf("%7u ms  %s\n", g_now, s); }
};
extern HostSerial Serial;
typedef void *TaskHandle_t;
#define pdMS_TO_TICKS(ms) (ms)
void vTaskDelay(uint32_t ms);
inline int xTaskCreatePinnedToCore(void (*)(void *), const char *, int, void *, int, void *, int) { return 1; }
