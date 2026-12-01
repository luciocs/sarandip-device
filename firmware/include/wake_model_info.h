// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 The Sarandip Casa authors
#pragma once
// Wake model id and operating point. Firmware builds get these from tools/wake_model.py (custom_wake_model);
// the host tests fall back to the public default below.
#ifndef WAKE_MODEL_NAME
#define WAKE_MODEL_NAME "hey_jarvis"
#endif
#ifndef WAKE_MODEL_CUTOFF
#define WAKE_MODEL_CUTOFF 0.97f
#endif
#ifndef WAKE_MODEL_WINDOW
#define WAKE_MODEL_WINDOW 5
#endif
#ifndef WAKE_MODEL_ARENA
#define WAKE_MODEL_ARENA 22860
#endif
