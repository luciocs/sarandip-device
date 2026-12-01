// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 The Sarandip Casa authors
#pragma once
// Device credentials in NVS with an atomic switch (host-testable through the Kv interface).
//
// Layout (NVS namespaces, max 15 chars):
//   sc_cred   active = 'a' | 'b'     pointer to the slot in use; portal = 1 when the owner asked for setup
//   sc_cred_a ssid pass base ws tz dev token ok
//   sc_cred_b same keys
// Commit writes the INACTIVE slot (erase, fields, then the "ok" marker last) and only then flips the pointer.
// A power cut at any point leaves either the old or the new set active, never a mix. NVS writes of one key
// are atomic in ESP-IDF, and every put is committed before the next one starts.
#include "provision.h"

#include <stdint.h>
#include <string.h>

struct Kv {
  virtual ~Kv() {}
  virtual bool getStr(const char *ns, const char *key, char *out, size_t cap) = 0;   // false if absent / too long
  virtual bool setStr(const char *ns, const char *key, const char *val) = 0;
  virtual bool getU8(const char *ns, const char *key, uint8_t &out) = 0;
  virtual bool setU8(const char *ns, const char *key, uint8_t val) = 0;
  virtual bool eraseNs(const char *ns) = 0;
};

struct DeviceCreds {
  char ssid[PV_SSID_MAX + 1];
  char pass[PV_PASS_MAX + 1];
  char base[PV_URL_MAX + 1];
  char wsUrl[200];
  char tz[PV_TZ_MAX + 1];
  char deviceId[PV_DEVID_MAX + 1];
  char token[PV_TOKEN_MAX + 1];
};

static const char *const CRED_NS = "sc_cred";
static const char *const CRED_NS_A = "sc_cred_a";
static const char *const CRED_NS_B = "sc_cred_b";

inline bool credsValid(const DeviceCreds &c, bool allowHttp) {
  char norm[PV_URL_MAX + 1];
  return pvSsidOk(c.ssid) && pvPassOk(c.pass) && pvBaseUrlNormalize(c.base, allowHttp, norm, sizeof norm) &&
         !strcmp(norm, c.base) && pvDeviceIdOk(c.deviceId) && pvTokenOk(c.token) &&
         (!c.wsUrl[0] || pvWsUrlOk(c.wsUrl, allowHttp)) && (!c.tz[0] || pvTzOk(c.tz));
}

inline bool credsEqual(const DeviceCreds &x, const DeviceCreds &y) {
  return !strcmp(x.ssid, y.ssid) && !strcmp(x.pass, y.pass) && !strcmp(x.base, y.base) && !strcmp(x.wsUrl, y.wsUrl) &&
         !strcmp(x.tz, y.tz) && !strcmp(x.deviceId, y.deviceId) && !strcmp(x.token, y.token);
}

inline bool credsLoadSlot(Kv &kv, const char *ns, DeviceCreds &c, bool allowHttp) {
  memset(&c, 0, sizeof c);
  uint8_t ok = 0;
  if (!kv.getU8(ns, "ok", ok) || ok != 1) return false;
  if (!kv.getStr(ns, "ssid", c.ssid, sizeof c.ssid)) return false;
  if (!kv.getStr(ns, "pass", c.pass, sizeof c.pass)) return false;
  if (!kv.getStr(ns, "base", c.base, sizeof c.base)) return false;
  if (!kv.getStr(ns, "dev", c.deviceId, sizeof c.deviceId)) return false;
  if (!kv.getStr(ns, "token", c.token, sizeof c.token)) return false;
  if (!kv.getStr(ns, "ws", c.wsUrl, sizeof c.wsUrl)) c.wsUrl[0] = 0;
  if (!kv.getStr(ns, "tz", c.tz, sizeof c.tz)) c.tz[0] = 0;
  if (!credsValid(c, allowHttp)) { memset(&c, 0, sizeof c); return false; }
  return true;
}

// Active slot letter ('a', 'b') or 0 when none.
inline char credsActiveSlot(Kv &kv) {
  uint8_t a = 0;
  if (!kv.getU8(CRED_NS, "active", a)) return 0;
  return (a == 'a' || a == 'b') ? (char)a : 0;
}

// Loads the active set. If the pointer is missing or its slot is unusable, a complete other slot is used.
inline bool credsLoad(Kv &kv, DeviceCreds &c, bool allowHttp) {
  char a = credsActiveSlot(kv);
  if (a == 'a' && credsLoadSlot(kv, CRED_NS_A, c, allowHttp)) return true;
  if (a == 'b' && credsLoadSlot(kv, CRED_NS_B, c, allowHttp)) return true;
  if (a != 'a' && credsLoadSlot(kv, CRED_NS_A, c, allowHttp)) return true;
  if (a != 'b' && credsLoadSlot(kv, CRED_NS_B, c, allowHttp)) return true;
  memset(&c, 0, sizeof c);
  return false;
}

// Stores a verified set atomically. False = nothing changed for the device (the old set stays active).
inline bool credsCommit(Kv &kv, const DeviceCreds &c, bool allowHttp) {
  if (!credsValid(c, allowHttp)) return false;
  char a = credsActiveSlot(kv);
  const char *ns = (a == 'a') ? CRED_NS_B : CRED_NS_A;
  uint8_t next = (a == 'a') ? 'b' : 'a';
  if (!kv.eraseNs(ns)) return false;
  if (!kv.setStr(ns, "ssid", c.ssid) || !kv.setStr(ns, "pass", c.pass) || !kv.setStr(ns, "base", c.base) ||
      !kv.setStr(ns, "ws", c.wsUrl) || !kv.setStr(ns, "tz", c.tz) || !kv.setStr(ns, "dev", c.deviceId) ||
      !kv.setStr(ns, "token", c.token))
    return false;
  if (!kv.setU8(ns, "ok", 1)) return false;
  DeviceCreds back;
  if (!credsLoadSlot(kv, ns, back, allowHttp) || !credsEqual(back, c)) return false;   // read-back
  if (!kv.setU8(CRED_NS, "active", next)) return false;
  return true;
}

// Owner asked for the setup portal (gesture). Cleared when read.
inline bool credsTakePortalRequest(Kv &kv) {
  uint8_t v = 0;
  if (!kv.getU8(CRED_NS, "portal", v) || v != 1) return false;
  kv.setU8(CRED_NS, "portal", 0);
  return true;
}
inline bool credsRequestPortal(Kv &kv) { return kv.setU8(CRED_NS, "portal", 1); }

// Factory reset: both slots and the pointer.
inline bool credsFactoryReset(Kv &kv) {
  bool a = kv.eraseNs(CRED_NS_A), b = kv.eraseNs(CRED_NS_B), p = kv.eraseNs(CRED_NS);
  return a && b && p;
}
