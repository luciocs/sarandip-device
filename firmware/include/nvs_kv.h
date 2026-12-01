// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 The Sarandip Casa authors
#pragma once
// Kv (cred_store.h) on top of the Arduino Preferences / ESP-IDF NVS. Every put is committed before it returns.
#include <Preferences.h>
#include "cred_store.h"

struct NvsKv : Kv {
  bool getStr(const char *ns, const char *key, char *out, size_t cap) override {
    Preferences p; if (!p.begin(ns, true)) return false;
    bool ok = p.isKey(key);
    if (ok) ok = p.getString(key, out, cap) > 0;   // length incl. NUL; 0 = missing or does not fit
    p.end(); return ok;
  }
  bool setStr(const char *ns, const char *key, const char *val) override {
    Preferences p; if (!p.begin(ns, false)) return false;
    bool ok = p.putString(key, val) == strlen(val) || (!val[0] && p.isKey(key));
    p.end(); return ok;
  }
  bool getU8(const char *ns, const char *key, uint8_t &out) override {
    Preferences p; if (!p.begin(ns, true)) return false;
    bool ok = p.isKey(key); if (ok) out = p.getUChar(key, 0);
    p.end(); return ok;
  }
  bool setU8(const char *ns, const char *key, uint8_t v) override {
    Preferences p; if (!p.begin(ns, false)) return false;
    bool ok = p.putUChar(key, v) == 1; p.end(); return ok;
  }
  bool eraseNs(const char *ns) override {
    Preferences p; if (!p.begin(ns, false)) return false;
    bool ok = p.clear(); p.end(); return ok;
  }
};
