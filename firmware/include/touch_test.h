// SPDX-License-Identifier: Apache-2.0
// Wrist pad on GPIO14 (TOUCH14): start listening like a wake word, or barge-in while speaking.
#pragma once
#include <Arduino.h>

#ifndef TOUCH_TEST_GPIO
#define TOUCH_TEST_GPIO 14
#endif

// Optional brief ring flash (unused once a press starts listening; LED follows state).
extern volatile uint16_t ledTouchPulse;

// loop() / playback: set by a confirmed press, consumed on the main path.
extern volatile bool touchListenReq;   // start a listen turn (button / barge-in)
extern volatile bool touchBargeListen; // set with touchListenReq -> doTurn("barge-in"); else doTurn("button")
extern volatile bool touchStopPlay;    // stop current playback immediately
extern volatile bool touchLoopReady;   // true once loop() is running (false in setup portal)

void touchTestSetup();
String touchStatusJson();
void touchHandlePress();       // defined in main.cpp: policy for one press
void touchStartTestSpeak();    // serial 'p': 2.5 s tone in ST_SPEAKING (offline barge test)
void touchPollSerialIfSetup(); // 't'/'p' while the setup portal owns the CPU
