// SPDX-License-Identifier: Apache-2.0
// Host test: setup-form validation, pairing request/response, BOOT-button gestures, portal decisions.
//   tools/run_host_tests.sh
#include "provision.h"
#include <stdio.h>

static int g_fail = 0;
static void expect(bool c, const char *m) { if (!c) { fprintf(stderr, "FAIL %s\n", m); g_fail++; } }

static void validation() {
  expect(pvSsidOk("HomeNet") && pvSsidOk("Casa 2.4G") && pvSsidOk("12345678901234567890123456789012"), "ssid ok");
  expect(!pvSsidOk("") && !pvSsidOk("123456789012345678901234567890123") && !pvSsidOk("a\nb") && !pvSsidOk(nullptr), "ssid bad");
  expect(pvPassOk("") && pvPassOk("12345678") && pvPassOk("with spaces ok!"), "pass ok (empty = open)");
  expect(!pvPassOk("1234567") && !pvPassOk("tab\there1"), "pass bad");
  char hex64[65]; for (int i = 0; i < 64; i++) hex64[i] = "0123456789abcdef"[i % 16]; hex64[64] = 0;
  expect(pvPassOk(hex64), "64-hex psk ok");
  hex64[10] = 'z'; expect(!pvPassOk(hex64), "64 non-hex bad");

  char out[160];
  expect(pvPairingCodeNormalize("  AB3D-EF7H ", out, sizeof out) && !strcmp(out, "AB3D-EF7H"), "code trimmed, dash kept");
  expect(pvPairingCodeNormalize("ab3d ef7h", out, sizeof out) && !strcmp(out, "AB3DEF7H"), "spaces removed, upper-cased (server ignores both)");
  expect(pvPairingCodeNormalize("k7Q2", out, sizeof out), "code 4 chars");
  expect(!pvPairingCodeNormalize("abc", out, sizeof out) && !pvPairingCodeNormalize("x\"y12", out, sizeof out) &&
         !pvPairingCodeNormalize("", out, sizeof out) && !pvPairingCodeNormalize("AB3D_EF7H", out, sizeof out), "code bad");
  expect(!pvPairingCodeNormalize("0123456789012345678901234567890123", out, sizeof out), "code too long");

  expect(pvBaseUrlNormalize("https://voice.example.workers.dev/", false, out, sizeof out) && !strcmp(out, "https://voice.example.workers.dev"), "url trailing slash");
  expect(pvBaseUrlNormalize(" https://example.com:8443/sarandip ", false, out, sizeof out) && !strcmp(out, "https://example.com:8443/sarandip"), "url port + prefix");
  expect(!pvBaseUrlNormalize("http://192.168.0.10:8787", false, out, sizeof out), "http refused by default");
  expect(pvBaseUrlNormalize("http://192.168.0.10:8787", true, out, sizeof out), "http allowed in dev builds");
  expect(!pvBaseUrlNormalize("https://user:pw@example.com", false, out, sizeof out), "no userinfo");
  expect(!pvBaseUrlNormalize("https://example.com/?x=1", false, out, sizeof out), "no query");
  expect(!pvBaseUrlNormalize("https://", false, out, sizeof out) && !pvBaseUrlNormalize("https://:443", false, out, sizeof out), "no host");
  expect(!pvBaseUrlNormalize("https://example.com:0", false, out, sizeof out) && !pvBaseUrlNormalize("https://example.com:70000", false, out, sizeof out), "port range");
  expect(!pvBaseUrlNormalize("ftp://example.com", true, out, sizeof out) && !pvBaseUrlNormalize("example.com", true, out, sizeof out), "scheme");
  expect(!pvBaseUrlNormalize("https://exa mple.com", false, out, sizeof out), "space");
  expect(pvWsUrlOk("wss://voice.example.workers.dev/v1/devices/stream", false) && !pvWsUrlOk("ws://x.example/v1", false) &&
         !pvWsUrlOk("https://x.example", false), "ws url");
  expect(pvTokenOk("abcdefghijklmnop") && !pvTokenOk("short") && !pvTokenOk("has space in the token"), "token");
  expect(pvDeviceIdOk("dev_01") && pvDeviceIdOk("sc-a0b1c2d3e4f5") && !pvDeviceIdOk("") && !pvDeviceIdOk("a/b") && !pvDeviceIdOk("a.b"), "device id (server regex)");
  expect(pvTzOk("America/Sao_Paulo") && pvTzOk("UTC") && pvTzOk("Etc/GMT+3") && !pvTzOk("a b"), "tz");
  uint8_t mac[6] = {0xA0, 0xB1, 0xC2, 0xD3, 0xE4, 0xF5};
  pvHardwareId(mac, out, sizeof out);
  expect(!strcmp(out, "sc-a0b1c2d3e4f5"), "hardware id from MAC");
}

static void json() {
  char b[256];
  int n = pvBuildPairRequest(b, sizeof b, "AB3D-EF7H", "sc-a0b1c2d3e4f5", "1.0.0");
  expect(n > 0 && !strcmp(b, "{\"pairing_code\":\"AB3D-EF7H\",\"device_id\":\"sc-a0b1c2d3e4f5\",\"fw_version\":\"1.0.0\"}"), "pair request body");
  n = pvBuildPairRequest(b, sizeof b, "AB\"C", "x\\y", "v");
  expect(n > 0 && strstr(b, "\"AB\\\"C\"") && strstr(b, "\"x\\\\y\""), "request escaped");
  expect(pvBuildPairRequest(b, 20, "ABCD", "dev", "v") == -1, "request too long");
  n = pvBuildPairRequest(b, sizeof b, "K7MP2Q0D", "sc-a0b1c2d3e4f5", "0.1.3", true);
  expect(n > 0 && !strcmp(b, "{\"pairing_code\":\"K7MP2Q0D\",\"device_id\":\"sc-a0b1c2d3e4f5\",\"fw_version\":\"0.1.3\",\"claim\":\"device\"}"), "claim request body");
  n = pvBuildPairRequest(b, sizeof b, "K7MP2Q0D", "sc-a0b1c2d3e4f5", "0.1.3", true, "00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff");
  expect(n > 0 && !strcmp(b, "{\"pairing_code\":\"K7MP2Q0D\",\"device_id\":\"sc-a0b1c2d3e4f5\",\"fw_version\":\"0.1.3\",\"claim\":\"device\",\"device_secret\":\"00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff\"}"), "claim request with device secret");
  n = pvBuildPairRequest(b, sizeof b, "AB3D-EF7H", "dev", "v", false, "0011");
  expect(n > 0 && !strstr(b, "device_secret") && !strstr(b, "claim"), "secret only with claim");
  expect(pvBuildPairRequest(b, 120, "K7MP2Q0D", "sc-a0b1c2d3e4f5", "0.1.3", true, "00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff") == -1, "claim request too long");

  char v[64];
  expect(pvJsonGetString("{\"a\":1,\"b\":{\"c\":\"x\"},\"d\":[1,\"}\"],\"key\":\"va\\\"l\\u0041\"}", "key", v, sizeof v) == 1 && !strcmp(v, "va\"lA"), "nested skip + escapes");
  expect(pvJsonGetString("{\"key\":\"x\"}", "missing", v, sizeof v) == 0, "absent");
  expect(pvJsonGetString("{\"key\":5}", "key", v, sizeof v) == 0, "not a string");
  expect(pvJsonGetString("{\"b\":{\"key\":\"inner\"}}", "key", v, sizeof v) == 0, "nested key is not top-level");
  expect(pvJsonGetString("{\"key\":\"abc", "key", v, sizeof v) == -1, "unterminated");
  expect(pvJsonGetString("not json", "key", v, sizeof v) == -1, "not an object");
  expect(pvJsonGetString("{\"key\":\"\\u00e9\"}", "key", v, sizeof v) == -1, "non-ascii escape refused");
  expect(pvJsonGetString("{\"key\":\"0123456789\"}", "key", v, 5) == -1, "does not fit");
}

static void pairResponse() {
  PairResponse r;
  const char *ok = "{\"device_id\":\"dev_7f3a\",\"token\":\"tok_0123456789abcdefABCDEF\",\"base_url\":\"https://voice.example.workers.dev/\","
                   "\"ws_url\":\"wss://voice.example.workers.dev/v1/devices/stream\",\"tz\":\"America/Sao_Paulo\"}";
  expect(pvParsePairResponse(ok, false, r) == PAIR_OK, "200 parsed");
  expect(!strcmp(r.deviceId, "dev_7f3a") && !strcmp(r.baseUrl, "https://voice.example.workers.dev") && !strcmp(r.tz, "America/Sao_Paulo") &&
         !strcmp(r.wsUrl, "wss://voice.example.workers.dev/v1/devices/stream") && strlen(r.token) == 26, "fields");
  expect(pvParsePairResponse("{\"device_id\":\"d1\",\"token\":\"tok_0123456789abcdef\"}", false, r) == PAIR_OK && !r.baseUrl[0] && !r.wsUrl[0], "optional fields absent");
  // Shape of PROTOCOL.md 2.2 (server repo): token is 32-byte base64url, tz defaults to UTC.
  expect(pvParsePairResponse("{\n  \"device_id\": \"dev_home01\",\n  \"token\": \"q1w2e3r4t5y6u7i8o9p0a1s2d3f4g5h6j7k8l9z0x1c\",\n"
                             "  \"base_url\": \"https://voice.example.workers.dev\",\n  \"ws_url\": \"wss://voice.example.workers.dev/v1/devices/stream\",\n  \"tz\": \"UTC\"\n}", false, r) == PAIR_OK &&
         !strcmp(r.tz, "UTC") && !strcmp(r.deviceId, "dev_home01"), "PROTOCOL.md 2.2 sample (pretty-printed)");
  expect(pvParsePairResponse("{\"device_id\":\"d1\"}", false, r) == PAIR_ERR_BAD_RESPONSE, "no token");
  expect(pvParsePairResponse("{\"device_id\":\"d1\",\"token\":\"short\"}", false, r) == PAIR_ERR_BAD_RESPONSE, "short token");
  expect(pvParsePairResponse("{\"token\":\"tok_0123456789abcdef\"}", false, r) == PAIR_ERR_BAD_RESPONSE, "no device id");
  expect(pvParsePairResponse("{\"device_id\":\"d1\",\"token\":\"tok_0123456789abcdef\",\"base_url\":\"http://evil.example\"}", false, r) == PAIR_ERR_BAD_RESPONSE, "http base refused");
  expect(pvParsePairResponse("{\"device_id\":\"d1\",\"token\":\"tok_0123456789abcdef\",\"tz\":\"bad tz\"}", false, r) == PAIR_OK && !r.tz[0], "bad tz ignored");

  expect(pvPairStatusFromHttp(200) == PAIR_OK && pvPairStatusFromHttp(404) == PAIR_ERR_CODE_INVALID &&
         pvPairStatusFromHttp(410) == PAIR_ERR_CODE_EXPIRED && pvPairStatusFromHttp(429) == PAIR_ERR_RATE_LIMITED &&
         pvPairStatusFromHttp(400) == PAIR_ERR_BAD_REQUEST && pvPairStatusFromHttp(500) == PAIR_ERR_SERVER &&
         pvPairStatusFromHttp(-2) == PAIR_ERR_UNREACHABLE && pvPairStatusFromHttp(401) == PAIR_ERR_CODE_INVALID, "status mapping");
  expect(pvPairStatusFromHttp(403) == PAIR_ERR_CLAIM_CLOSED && !strcmp(pvPairStatusName(PAIR_ERR_CLAIM_CLOSED), "claim_closed"), "claim closed");
  expect(!strcmp(pvPairStatusName(PAIR_ERR_CODE_EXPIRED), "code_expired"), "status name");
}

static void gestures() {
  Gesture g; uint32_t t = 1000;
  expect(g.update(true, t) == GE_NONE, "press");
  expect(g.update(false, t + 300) == GE_NONE, "short press: nothing (push-to-talk handled elsewhere)");
  g.update(true, t = 5000);
  GestureEvent e = GE_NONE; uint32_t k;
  for (k = 0; k <= 3000 && e == GE_NONE; k += 50) e = g.update(true, t + k);
  expect(e == GE_SUPPRESS_TURN && g.holding(), "3 s: drop the turn");
  expect(g.update(false, t + 4000) == GE_CANCELLED, "release before 10 s: cancelled");
  g.update(true, t = 20000);
  bool sawPortal = false;
  for (k = 0; k <= 12000; k += 50) if (g.update(true, t + k) == GE_PORTAL_ARMED) sawPortal = true;
  expect(sawPortal, "10 s: portal armed");
  expect(g.update(false, t + 12050) == GE_OPEN_PORTAL, "release 10..25 s: open portal");
  g.update(true, t = 50000);
  bool sawReset = false;
  for (k = 0; k <= 26000; k += 50) if (g.update(true, t + k) == GE_RESET_ARMED) sawReset = true;
  expect(sawReset, "25 s: reset armed");
  expect(g.update(false, t + 26050) == GE_FACTORY_RESET, "release after 25 s: factory reset");
  // millis() wrap-around
  Gesture w; w.update(true, 0xFFFFF000u);
  bool armed = false;
  for (k = 0; k <= 11000; k += 100) if (w.update(true, 0xFFFFF000u + k) == GE_PORTAL_ARMED) armed = true;
  expect(armed && w.update(false, 0xFFFFF000u + 11100) == GE_OPEN_PORTAL, "wrap-around safe");
}

static void portal() {
  expect(pvShouldEnterPortal(false, false) && pvShouldEnterPortal(true, true) && !pvShouldEnterPortal(true, false), "portal entry");
  expect(!pvPortalShouldExit(false, false, PORTAL_IDLE_EXIT_MS * 3, 0), "no creds: never times out");
  expect(pvPortalShouldExit(true, false, PORTAL_IDLE_EXIT_MS + 5, 0), "creds: idle timeout");
  expect(!pvPortalShouldExit(true, true, PORTAL_IDLE_EXIT_MS + 5, 0), "busy: no timeout");
  expect(!pvPortalShouldExit(true, false, 1000, 0), "recent activity");
  expect(pvSaveMode(true, false) == SAVE_PAIR && pvSaveMode(true, true) == SAVE_PAIR, "code -> pair");
  expect(pvSaveMode(false, true) == SAVE_WIFI_ONLY && pvSaveMode(false, false) == SAVE_REJECT, "no code -> wifi only when paired");
  expect(pvClaimSaveMode(true, true) == SAVE_WIFI_ONLY && pvClaimSaveMode(true, false) == SAVE_PAIR && pvClaimSaveMode(false, true) == SAVE_PAIR &&
         pvClaimSaveMode(false, false) == SAVE_PAIR, "claim device: same server keeps the token");
}

// Mute-switch gesture simulator: drives the switch with a 10 ms poll, like the firmware task.
struct MuteSim {
  MuteGesture g; uint32_t t = 5000; bool pos = false;   // starts open (not muted)
  int portal = 0, reset = 0, armP = 0, armR = 0, cancel = 0;
  void step(bool p) {
    switch (g.update(p, t)) {
      case GE_OPEN_PORTAL: portal++; break;
      case GE_FACTORY_RESET: reset++; break;
      case GE_PORTAL_ARMED: armP++; break;
      case GE_RESET_ARMED: armR++; break;
      case GE_CANCELLED: cancel++; break;
      default: break;
    }
    t += 10;
  }
  void hold(uint32_t ms) { for (uint32_t k = 0; k < ms; k += 10) step(pos); }
  // One clean flip, then rest `gapMs` in the new position.
  void flip(uint32_t gapMs) { pos = !pos; hold(gapMs); }
  // A bouncy flip: the contact chatters for ~25 ms before settling.
  void bouncyFlip(uint32_t gapMs) { bool n = !pos; step(n); step(!n); step(n); pos = n; hold(gapMs); }
};

static void muteGestures() {
  { MuteSim s; s.hold(100); s.flip(500); s.flip(10000);
    expect(!s.portal && !s.reset && !s.armP && !s.armR, "mute/unmute (2 flips) triggers nothing"); }
  { MuteSim s; s.hold(100); for (int i = 0; i < 4; i++) { s.flip(300); }
    s.hold(10000);
    expect(!s.armP && !s.portal, "4 quick flips trigger nothing"); }
  { MuteSim s; s.hold(100); for (int i = 0; i < 5; i++) { s.flip(1500); }
    s.hold(10000);
    expect(!s.armP && !s.portal, "5 flips spread over more than 5 s trigger nothing"); }
  { MuteSim s; s.hold(100); for (int i = 0; i < 6; i++) { s.flip(3500); }
    s.hold(10000);
    expect(!s.armP && !s.portal, "flips 3.5 s apart never form a burst"); }
  { MuteSim s; s.hold(100); for (int i = 0; i < 5; i++) s.flip(i < 4 ? 600 : 60);
    expect(s.armP == 1 && s.g.armed() == MG_PORTAL && !s.portal, "5 flips in ~3 s: blue armed, not executed yet");
    s.hold(2900); expect(!s.portal, "still waiting for the 3 s confirmation");
    s.hold(200); expect(s.portal == 1 && !s.reset && s.g.armed() == MG_NONE, "portal opens after 3 s untouched"); }
  { MuteSim s; s.hold(100); for (int i = 0; i < 5; i++) { s.bouncyFlip(i < 4 ? 600 : 0); }
    s.hold(3500);
    expect(s.portal == 1, "contact bounce is filtered: 5 bouncy flips = 5 flips"); }
  { MuteSim s; s.hold(100); bool p = s.pos;
    for (int k = 0; k < 30; k++) { s.step(!p); s.step(p); }   // 20 ms glitches, never stable 40 ms
    s.hold(5000); expect(!s.armP && !s.portal, "short glitches are not flips"); }
  { MuteSim s; s.hold(100); for (int i = 0; i < 10; i++) s.flip(i < 9 ? 700 : 60);
    expect(s.armP == 1 && s.armR == 1 && s.g.armed() == MG_RESET && !s.reset, "10 flips in ~6.3 s: blue then red, not executed yet");
    s.hold(3100); expect(s.reset == 1 && !s.portal, "factory reset after 3 s untouched (never the portal)"); }
  { MuteSim s; s.hold(100); for (int i = 0; i < 7; i++) { s.flip(i < 6 ? 600 : 0); }
    s.hold(3100);
    expect(s.portal == 1 && !s.reset, "6-9 flips: portal"); }
  { MuteSim s; s.hold(100); for (int i = 0; i < 11; i++) { s.flip(i < 10 ? 500 : 0); }
    s.hold(5000);
    expect(s.cancel == 1 && !s.portal && !s.reset && s.g.armed() == MG_NONE, "11th flip cancels"); }
  { MuteSim s; s.hold(100); for (int i = 0; i < 10; i++) { s.flip(i < 4 ? 600 : (i < 9 ? 2000 : 0)); }
    s.hold(5000);
    expect(s.armP == 1 && s.cancel == 1 && !s.reset && !s.portal, "10 flips over more than 10 s cancel"); }
  { MuteSim s; s.hold(100); for (int i = 0; i < 11; i++) s.flip(i < 10 ? 500 : 0);   // cancelled burst
    s.flip(1000); s.flip(1000); s.flip(1000); s.hold(5000);
    expect(!s.portal && !s.reset, "flips right after a cancel stay ignored until 3 s quiet");
    for (int i = 0; i < 5; i++) { s.flip(i < 4 ? 600 : 0); }
    s.hold(3100);
    expect(s.portal == 1, "a fresh burst after the quiet time works again"); }
  { MuteSim s; s.t = 0xFFFFF000u; s.hold(100); for (int i = 0; i < 5; i++) { s.flip(i < 4 ? 600 : 0); }
    s.hold(3100);
    expect(s.portal == 1, "millis() wrap-around"); }
  { MuteSim s; s.pos = true; s.hold(100); for (int i = 0; i < 5; i++) { s.flip(i < 4 ? 600 : 0); }
    s.hold(3100);
    expect(s.portal == 1, "works when the device boots muted"); }
}

int main() {
  validation(); json(); pairResponse(); gestures(); muteGestures(); portal();
  if (g_fail) { fprintf(stderr, "%d failed\n", g_fail); return 1; }
  printf("ok test_provision\n");
  return 0;
}
