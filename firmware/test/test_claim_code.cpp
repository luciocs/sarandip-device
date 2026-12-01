// SPDX-License-Identifier: Apache-2.0
// Host test: on-device claim code (normalization, write-once provisioning, factory reset keeps it, lockout).
//   tools/run_host_tests.sh
#include "claim_code.h"
#include <map>
#include <stdio.h>
#include <string>

static int g_fail = 0;
static void expect(bool c, const char *m) { if (!c) { fprintf(stderr, "FAIL %s\n", m); g_fail++; } }

struct FakeKv : Kv {
  std::map<std::string, std::string> m;
  static std::string k(const char *ns, const char *key) { return std::string(ns) + "/" + key; }
  bool getStr(const char *ns, const char *key, char *out, size_t cap) override {
    auto it = m.find(k(ns, key)); if (it == m.end() || it->second.size() >= cap) return false;
    memcpy(out, it->second.c_str(), it->second.size() + 1); return true; }
  bool setStr(const char *ns, const char *key, const char *val) override { m[k(ns, key)] = val; return true; }
  bool getU8(const char *ns, const char *key, uint8_t &out) override {
    auto it = m.find(k(ns, key)); if (it == m.end() || it->second.size() != 1) return false; out = (uint8_t)it->second[0]; return true; }
  bool setU8(const char *ns, const char *key, uint8_t v) override { m[k(ns, key)] = std::string(1, (char)v); return true; }
  bool eraseNs(const char *ns) override {
    std::string p = std::string(ns) + "/";
    for (auto it = m.begin(); it != m.end();) { if (it->first.compare(0, p.size(), p) == 0) it = m.erase(it); else ++it; }
    return true; }
};

int main() {
  char n[16];
  expect(pvClaimNormalize("ab3d-ef7h", n, sizeof n) && !strcmp(n, "AB3DEF7H"), "lower case + hyphen");
  expect(pvClaimNormalize(" K7MP 2Q0D ", n, sizeof n) && !strcmp(n, "K7MP2Q0D"), "spaces");
  expect(pvClaimNormalize("k7mp-2qod", n, sizeof n) && !strcmp(n, "K7MP2Q0D"), "O reads as zero");
  expect(!pvClaimNormalize("AB3D-EF7", n, sizeof n), "too short");
  expect(!pvClaimNormalize("AB3D-EF7HJ", n, sizeof n), "too long");
  expect(!pvClaimNormalize("AB3D-EF7I", n, sizeof n), "I not in alphabet");
  expect(!pvClaimNormalize("AB3D_EF7H", n, sizeof n), "underscore");
  expect(!pvClaimNormalize("AB3D-EF7H", n, 8), "buffer too small");
  expect(pvClaimEqual("AB3DEF7H", "AB3DEF7H") && !pvClaimEqual("AB3DEF7H", "AB3DEF7J") && !pvClaimEqual("AB3DEF7H", "AB3D"), "equal");

  FakeKv kv;
  char c[16];
  expect(!claimLoad(kv, c, sizeof c) && c[0] == 0, "no code = legacy");
  expect(claimProvision(kv, "nope") == CLAIM_SET_INVALID, "invalid provision");
  expect(claimProvision(kv, "k7mp-2q0d") == CLAIM_SET_OK, "provision");
  expect(claimLoad(kv, c, sizeof c) && !strcmp(c, "K7MP2Q0D"), "stored normalized");
  expect(claimProvision(kv, "K7MP 2Q0D") == CLAIM_SET_SAME, "same again");
  expect(claimProvision(kv, "AB3D-EF7H") == CLAIM_SET_EXISTS, "write-once");
  expect(claimLoad(kv, c, sizeof c) && !strcmp(c, "K7MP2Q0D"), "unchanged after refused overwrite");

  // Factory reset erases the credential namespaces only.
  kv.setStr(CRED_NS_A, "token", "x"); kv.setU8(CRED_NS, "active", 'a');
  expect(credsFactoryReset(kv), "factory reset");
  expect(claimLoad(kv, c, sizeof c) && !strcmp(c, "K7MP2Q0D"), "claim survives factory reset");

  // NVS image written by tools/make_claim_nvs.py stores the display form; it loads normalized.
  FakeKv img; img.setStr(CLAIM_NS, "code", "K7MP-2Q0D");
  expect(claimLoad(img, c, sizeof c) && !strcmp(c, "K7MP2Q0D"), "display form in NVS");

  // Lockout.
  expect(pvClaimLockMs(0) == 0 && pvClaimLockMs(4) == 0, "free tries");
  expect(pvClaimLockMs(5) == 30000 && pvClaimLockMs(6) == 60000 && pvClaimLockMs(7) == 120000, "doubling");
  expect(pvClaimLockMs(20) == CLAIM_LOCK_MAX_MS && pvClaimLockMs(255) == CLAIM_LOCK_MAX_MS, "cap 1 h");
  ClaimGuard g; g.begin(kv, 1000);
  expect(g.waitMs(1000) == 0, "not locked at start");
  for (int i = 0; i < 4; i++) expect(!g.check(kv, c, "AB3D-EF7H", 2000 + i) && g.waitMs(2000 + i) == 0, "wrong, still free");
  expect(!g.check(kv, c, "AB3D-EF7H", 3000) && g.waitMs(3000) == 30000, "5th wrong locks 30 s");
  expect(!g.check(kv, c, "K7MP-2Q0D", 4000), "right code refused while locked");
  uint8_t f = 0; expect(kv.getU8(CLAIM_NS, "fails", f) && f == 5, "fails persisted");
  ClaimGuard g2; g2.begin(kv, 50);   // restart: lock starts again from boot
  expect(g2.waitMs(50) == 30000 && g2.waitMs(30050) == 0, "lock survives restart");
  expect(!g2.check(kv, c, "garbage", 30050) && g2.waitMs(30050) == 60000, "6th wrong 60 s");
  expect(g2.check(kv, c, "k7mp 2q0d", 90050), "right code after the lock");
  expect(kv.getU8(CLAIM_NS, "fails", f) && f == 0 && g2.waitMs(90051) == 0, "reset on success");

  // Device secret: created once from the random source, then kept (also across a factory reset).
  struct R { static void fill(uint8_t *b, size_t n) { for (size_t i = 0; i < n; i++) b[i] = (uint8_t)(i * 7 + 1); } };
  struct R2 { static void fill(uint8_t *b, size_t n) { memset(b, 0xee, n); } };
  char sec[80], sec2[80];
  expect(claimDeviceSecret(kv, sec, sizeof sec, R::fill) && strlen(sec) == 64 && !strncmp(sec, "01080f16", 8), "secret created");
  expect(claimDeviceSecret(kv, sec2, sizeof sec2, R2::fill) && !strcmp(sec, sec2), "secret kept");
  credsFactoryReset(kv);
  expect(claimDeviceSecret(kv, sec2, sizeof sec2, R2::fill) && !strcmp(sec, sec2), "secret survives factory reset");
  kv.setStr(CLAIM_NS, "dsec", "not-hex");
  expect(claimDeviceSecret(kv, sec2, sizeof sec2, R2::fill) && !strncmp(sec2, "eeee", 4), "bad secret replaced");
  expect(!claimDeviceSecret(kv, sec2, 10, R2::fill), "small buffer");

  if (g_fail) { fprintf(stderr, "%d failure(s)\n", g_fail); return 1; }
  printf("test_claim_code: ok\n");
  return 0;
}
