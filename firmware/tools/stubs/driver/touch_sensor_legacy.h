// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>
typedef int esp_err_t;
#define ESP_OK 0

typedef int touch_pad_t;
#define TOUCH_PAD_NUM1 1
#define TOUCH_PAD_NUM2 2
#define TOUCH_PAD_NUM14 14
#define TOUCH_FSM_MODE_TIMER 0
#define TOUCH_HVOLT_2V7 0
#define TOUCH_LVOLT_0V5 0
#define TOUCH_HVOLT_ATTEN_0V5 0
#define TOUCH_PAD_DENOISE_BIT4 0
#define TOUCH_PAD_DENOISE_CAP_L4 0
struct touch_pad_denoise_t { int grade, cap_level; };
extern uint32_t g_raw[16];
inline esp_err_t touch_pad_read_raw_data(touch_pad_t c, uint32_t *r) { *r = g_raw[c]; return ESP_OK; }
inline esp_err_t touch_pad_init() { return 0; }
inline esp_err_t touch_pad_set_fsm_mode(int) { return 0; }
inline esp_err_t touch_pad_set_voltage(int, int, int) { return 0; }
inline esp_err_t touch_pad_set_charge_discharge_times(int) { return 0; }
inline esp_err_t touch_pad_denoise_set_config(touch_pad_denoise_t *) { return 0; }
inline esp_err_t touch_pad_denoise_enable() { return 0; }
inline esp_err_t touch_pad_config(touch_pad_t) { return 0; }
inline esp_err_t touch_pad_fsm_start() { return 0; }
