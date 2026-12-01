// SPDX-License-Identifier: Apache-2.0
// Host test: NVS credential slots, atomic switch under simulated power loss, factory reset.
//   tools/run_host_tests.sh
#include "cred_store.h"
#include <map>
#include <stdio.h>
#include <string>

static int g_fail = 0;
static void expect(bool c, const char *m) { if (!c) { fprintf(stderr, "FAIL %s\n", m); g_fail++; } }

// In-memory NVS. writeBudget < 0 = unlimited; otherwise every write after the budget is lost (power cut).
struct FakeKv : Kv {
  std::map<std::string, std::string> m;
  int writeBudget = -1, writes = 0;
  bool spend() { if (writeBudget >= 0 && writes >= writeBudget) return false; writes++; return true; }
  static std::string k(const char *ns, const char *key) { return std::string(ns) + "/" + key; }
  bool getStr(const char *ns, const char *key, char *out, size_t cap) override {
    auto it = m.find(k(ns, key)); if (it == m.end() || it->second.size() >= cap) return false;
    memcpy(out, it->second.c_str(), it->second.size() + 1); return true; }
  bool setStr(const char *ns, const char *key, const char *val) override { if (!spend()) return false; m[k(ns, key)] = val; return true; }
  bool getU8(const char *ns, const char *key, uint8_t &out) override {
    auto it = m.find(k(ns, key)); if (it == m.end() || it->second.size() != 1) return false; out = (uint8_t)it->second[0]; return true; }
  bool setU8(const char *ns, const char *key, uint8_t v) override { if (!spend()) return false; m[k(ns, key)] = std::string(1, (char)v); return true; }
  bool eraseNs(const char *ns) override {
    if (!spend()) return false;
    std::string p = std::string(ns) + "/";
    for (auto it = m.begin(); it != m.end();) { if (it->first.compare(0, p.size(), p) == 0) it = m.erase(it); else ++it; }
    return true; }
};

static DeviceCreds mk(const char *ssid, const char *tok) {
  DeviceCreds c; memset(&c, 0, sizeof c);
  strcpy(c.ssid, ssid); strcpy(c.pass, "password123"); strcpy(c.base, "https://voice.example.workers.dev");
  strcpy(c.wsUrl, "wss://voice.example.workers.dev/v1/devices/stream"); strcpy(c.tz, "America/Sao_Paulo");
  strcpy(c.deviceId, "dev_01"); strcpy(c.token, tok);
  return c;
}

int main() {
  DeviceCreds a = mk("OldNet", "tok_old_0123456789abcdef"), b = mk("NewNet", "tok_new_0123456789abcdef"), got;
  {
    FakeKv kv;
    expect(!credsLoad(kv, got, false), "empty NVS: no creds");
    expect(credsCommit(kv, a, false) && credsLoad(kv, got, false) && credsEqual(got, a), "first commit");
    expect(credsActiveSlot(kv) == 'a', "slot a");
    expect(credsCommit(kv, b, false) && credsLoad(kv, got, false) && credsEqual(got, b) && credsActiveSlot(kv) == 'b', "second commit flips to b");
    expect(credsCommit(kv, a, false) && credsActiveSlot(kv) == 'a', "third commit back to a");
    DeviceCreds bad = b; strcpy(bad.base, "http://insecure.example");
    expect(!credsCommit(kv, bad, false) && credsLoad(kv, got, false) && credsEqual(got, a), "invalid set refused, old kept");
    // portal flag
    expect(!credsTakePortalRequest(kv), "no portal request");
    expect(credsRequestPortal(kv) && credsTakePortalRequest(kv) && !credsTakePortalRequest(kv), "portal request read once");
    expect(credsLoad(kv, got, false), "portal flag does not touch creds");
    expect(credsFactoryReset(kv) && !credsLoad(kv, got, false), "factory reset");
  }
  // Power cut after every possible number of writes during a commit: old or new, never a mix.
  int cases = 0, sawOld = 0, sawNew = 0;
  for (int budget = 0; budget < 40; budget++) {
    FakeKv kv;
    expect(credsCommit(kv, a, false), "setup");
    kv.writes = 0; kv.writeBudget = budget;
    bool ok = credsCommit(kv, b, false);
    kv.writeBudget = -1;
    bool have = credsLoad(kv, got, false);
    expect(have, "always something loadable after a cut");
    bool isOld = credsEqual(got, a), isNew = credsEqual(got, b);
    expect(isOld || isNew, "never a mixed set");
    if (ok) expect(isNew, "commit true -> new active");
    if (isOld) sawOld++;
    if (isNew) sawNew++;
    cases++;
  }
  expect(sawOld > 0 && sawNew > 0, "both outcomes reachable");
  // A torn slot (marker missing) behind a valid pointer falls back to the other complete slot.
  {
    FakeKv kv; credsCommit(kv, a, false); credsCommit(kv, b, false);
    kv.m.erase("sc_cred_b/ok");
    expect(credsLoad(kv, got, false) && credsEqual(got, a), "fallback to the other complete slot");
  }
  if (g_fail) { fprintf(stderr, "%d failed\n", g_fail); return 1; }
  printf("ok test_cred_store (%d power-cut cases)\n", cases);
  return 0;
}
