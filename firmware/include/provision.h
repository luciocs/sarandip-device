// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 The Sarandip Casa authors
#pragma once
// Provisioning logic shared by the captive portal and the firmware. Host-testable: no Arduino, no heap.
//   - input validation for the setup form (Wi-Fi, pairing code, server URL)
//   - the pairing request body and the response parser (POST {base}/v1/devices/pair)
//   - the BOOT-button gesture state machine (setup portal / factory reset)
// Secrets (Wi-Fi password, pairing code, device token) are never formatted into log strings here.

#include <ctype.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// ---------------------------------------------------------------- sizes
static const size_t PV_SSID_MAX = 32;      // 802.11 SSID
static const size_t PV_PASS_MAX = 64;      // WPA2 passphrase 8..63, or 64 hex PSK
static const size_t PV_CODE_MIN = 4, PV_CODE_MAX = 32;
static const size_t PV_URL_MAX = 159;      // fits char[160]
static const size_t PV_TOKEN_MIN = 16, PV_TOKEN_MAX = 256;
static const size_t PV_DEVID_MAX = 64;
static const size_t PV_TZ_MAX = 47;

// ---------------------------------------------------------------- validation
inline bool pvSsidOk(const char *s) {
  if (!s) return false;
  size_t n = strlen(s);
  if (n < 1 || n > PV_SSID_MAX) return false;
  for (size_t i = 0; i < n; i++) if ((unsigned char)s[i] < 0x20 || s[i] == 0x7f) return false;
  return true;
}

// Empty = open network. Otherwise WPA2: 8..63 printable ASCII, or exactly 64 hex digits.
inline bool pvPassOk(const char *s) {
  if (!s) return false;
  size_t n = strlen(s);
  if (n == 0) return true;
  if (n == 64) { for (size_t i = 0; i < n; i++) if (!isxdigit((unsigned char)s[i])) return false; return true; }
  if (n < 8 || n > 63) return false;
  for (size_t i = 0; i < n; i++) if ((unsigned char)s[i] < 0x20 || (unsigned char)s[i] > 0x7e) return false;
  return true;
}

// Copies s without leading/trailing ASCII whitespace. False if it does not fit.
inline bool pvTrimCopy(const char *s, char *dst, size_t cap) {
  if (!s || !dst || !cap) return false;
  while (*s && isspace((unsigned char)*s)) s++;
  size_t n = strlen(s);
  while (n && isspace((unsigned char)s[n - 1])) n--;
  if (n >= cap) return false;
  memcpy(dst, s, n); dst[n] = 0;
  return true;
}

// Pairing code as typed by the owner (server format XXXX-XXXX from 0-9 A-Z without I L O U). The server compares
// case-insensitively and ignores hyphens and spaces; here all whitespace is removed, letters are upper-cased and the
// result must be [A-Z0-9-]{4,32}. Hyphens are kept.
inline bool pvPairingCodeNormalize(const char *in, char *out, size_t cap) {
  if (!in || !out || !cap) return false;
  size_t n = 0;
  for (const char *p = in; *p; p++) {
    unsigned char c = (unsigned char)*p;
    if (isspace(c)) continue;
    if (!(isalnum(c) || c == '-')) return false;
    if (n + 1 >= cap || n >= PV_CODE_MAX) return false;
    out[n++] = (char)toupper(c);
  }
  out[n] = 0;
  return n >= PV_CODE_MIN;
}

// Server base URL: https://host[:port][/prefix] (http:// only when allowHttp). No user info, query, fragment or
// whitespace. A trailing '/' is removed. Writes the normalized URL to out.
inline bool pvBaseUrlNormalize(const char *in, bool allowHttp, char *out, size_t cap) {
  if (!pvTrimCopy(in, out, cap)) return false;
  size_t n = strlen(out);
  while (n && out[n - 1] == '/') out[--n] = 0;
  size_t skip;
  if (!strncmp(out, "https://", 8)) skip = 8;
  else if (allowHttp && !strncmp(out, "http://", 7)) skip = 7;
  else return false;
  if (n > PV_URL_MAX || n <= skip) return false;
  for (size_t i = 0; i < n; i++) {
    unsigned char c = (unsigned char)out[i];
    if (c <= 0x20 || c >= 0x7f || c == '@' || c == '?' || c == '#' || c == '\\' || c == '"' || c == '<' || c == '>') return false;
  }
  const char *host = out + skip;
  const char *end = strchr(host, '/');
  size_t hostLen = end ? (size_t)(end - host) : strlen(host);
  if (!hostLen) return false;
  const char *colon = (const char *)memchr(host, ':', hostLen);
  size_t nameLen = colon ? (size_t)(colon - host) : hostLen;
  if (!nameLen) return false;
  for (size_t i = 0; i < nameLen; i++) { unsigned char c = (unsigned char)host[i]; if (!(isalnum(c) || c == '-' || c == '.')) return false; }
  if (colon) {
    size_t pl = hostLen - nameLen - 1;
    if (pl < 1 || pl > 5) return false;
    long port = 0;
    for (size_t i = 1; i <= pl; i++) { if (!isdigit((unsigned char)colon[i])) return false; port = port * 10 + (colon[i] - '0'); }
    if (port < 1 || port > 65535) return false;
  }
  return true;
}

// WebSocket URL from the pairing response: wss://host[:port]/path (ws:// only when allowHttp).
inline bool pvWsUrlOk(const char *s, bool allowHttp) {
  if (!s) return false;
  char tmp[200];
  if (!strncmp(s, "wss://", 6)) { snprintf(tmp, sizeof tmp, "https://%s", s + 6); }
  else if (allowHttp && !strncmp(s, "ws://", 5)) { snprintf(tmp, sizeof tmp, "http://%s", s + 5); }
  else return false;
  if (strlen(s) > 190) return false;
  char norm[200];
  return pvBaseUrlNormalize(tmp, allowHttp, norm, sizeof norm);
}

inline bool pvTokenOk(const char *s) {
  if (!s) return false;
  size_t n = strlen(s);
  if (n < PV_TOKEN_MIN || n > PV_TOKEN_MAX) return false;
  for (size_t i = 0; i < n; i++) { unsigned char c = (unsigned char)s[i]; if (c <= 0x20 || c >= 0x7f) return false; }
  return true;
}

// Server rule: ^[A-Za-z0-9_-]{1,64}$
inline bool pvDeviceIdOk(const char *s) {
  if (!s) return false;
  size_t n = strlen(s);
  if (n < 1 || n > PV_DEVID_MAX) return false;
  for (size_t i = 0; i < n; i++) { unsigned char c = (unsigned char)s[i]; if (!(isalnum(c) || c == '_' || c == '-')) return false; }
  return true;
}

// IANA zone name such as "America/Sao_Paulo" or "UTC". Stored for diagnostics; the server owns local time.
inline bool pvTzOk(const char *s) {
  if (!s) return false;
  size_t n = strlen(s);
  if (n < 1 || n > PV_TZ_MAX) return false;
  for (size_t i = 0; i < n; i++) { unsigned char c = (unsigned char)s[i]; if (!(isalnum(c) || c == '/' || c == '_' || c == '-' || c == '+')) return false; }
  return true;
}

// Hardware id sent as device_id on pairing: "sc-" + 12 lower-case hex digits of the factory MAC. Not a secret.
inline void pvHardwareId(const uint8_t mac[6], char *out, size_t cap) {
  snprintf(out, cap, "sc-%02x%02x%02x%02x%02x%02x", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

// ---------------------------------------------------------------- JSON (flat objects only)
// Escapes s as a JSON string body (no quotes). False if it does not fit.
inline bool pvJsonEscape(const char *s, char *dst, size_t cap) {
  size_t o = 0;
  for (; *s; s++) {
    unsigned char c = (unsigned char)*s;
    char tmp[8]; const char *add; size_t al;
    if (c == '"') { add = "\\\""; al = 2; }
    else if (c == '\\') { add = "\\\\"; al = 2; }
    else if (c < 0x20) { snprintf(tmp, sizeof tmp, "\\u%04x", c); add = tmp; al = 6; }
    else { tmp[0] = (char)c; add = tmp; al = 1; }
    if (o + al >= cap) return false;
    memcpy(dst + o, add, al); o += al;
  }
  if (o >= cap) return false;
  dst[o] = 0;
  return true;
}

// {"pairing_code":"...","device_id":"...","fw_version":"..."[,"claim":"device"[,"device_secret":"..."]]}. Returns length,
// or -1 if it does not fit. claim = the setup portal checked this code against the claim code stored on the device
// (claim_code.h); deviceSecret (optional, claim only) = the device's own random secret, sent only over TLS.
inline int pvBuildPairRequest(char *dst, size_t cap, const char *code, const char *deviceId, const char *fw, bool claim = false,
                              const char *deviceSecret = nullptr) {
  char c[2 * PV_CODE_MAX + 8], d[2 * PV_DEVID_MAX + 8], f[96], sec[2 * 64 + 8];
  if (!pvJsonEscape(code, c, sizeof c) || !pvJsonEscape(deviceId, d, sizeof d) || !pvJsonEscape(fw, f, sizeof f)) return -1;
  bool withSecret = claim && deviceSecret && deviceSecret[0];
  if (withSecret && (strlen(deviceSecret) > 64 || !pvJsonEscape(deviceSecret, sec, sizeof sec))) return -1;
  if (!withSecret) sec[0] = 0;
  int n = snprintf(dst, cap, "{\"pairing_code\":\"%s\",\"device_id\":\"%s\",\"fw_version\":\"%s\"%s%s%s%s}", c, d, f,
                   claim ? ",\"claim\":\"device\"" : "", withSecret ? ",\"device_secret\":\"" : "", sec, withSecret ? "\"" : "");
  memset(sec, 0, sizeof sec);
  return (n < 0 || (size_t)n >= cap) ? -1 : n;
}

static inline const char *pvSkipWs(const char *p) { while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++; return p; }

// Skips one JSON value starting at p (string, number, literal, object or array). Returns the char after it or nullptr.
inline const char *pvSkipValue(const char *p) {
  p = pvSkipWs(p);
  if (*p == '"') {
    for (p++; *p; p++) { if (*p == '\\') { if (!*++p) return nullptr; } else if (*p == '"') return p + 1; }
    return nullptr;
  }
  if (*p == '{' || *p == '[') {
    int depth = 0; bool inStr = false;
    for (; *p; p++) {
      if (inStr) { if (*p == '\\') { if (!*++p) return nullptr; } else if (*p == '"') inStr = false; continue; }
      if (*p == '"') inStr = true;
      else if (*p == '{' || *p == '[') depth++;
      else if (*p == '}' || *p == ']') { if (--depth == 0) return p + 1; }
    }
    return nullptr;
  }
  const char *s = p;
  while (*p && *p != ',' && *p != '}' && *p != ']' && *p != ' ' && *p != '\r' && *p != '\n' && *p != '\t') p++;
  return p == s ? nullptr : p;
}

// Reads the top-level string member `key` of a JSON object. Decodes \" \\ \/ \b \f \n \r \t and \u00XX..\u007F.
// Returns 1 found, 0 absent (or not a string), -1 malformed / does not fit.
inline int pvJsonGetString(const char *json, const char *key, char *out, size_t cap) {
  if (!json || !key || !out || !cap) return -1;
  const char *p = pvSkipWs(json);
  if (*p != '{') return -1;
  p = pvSkipWs(p + 1);
  if (*p == '}') return 0;
  size_t klen = strlen(key);
  for (;;) {
    if (*p != '"') return -1;
    const char *ks = p + 1; const char *ke = ks;
    while (*ke && *ke != '"') { if (*ke == '\\') { if (!*++ke) return -1; } ke++; }
    if (*ke != '"') return -1;
    bool match = (size_t)(ke - ks) == klen && !memcmp(ks, key, klen);
    p = pvSkipWs(ke + 1);
    if (*p != ':') return -1;
    p = pvSkipWs(p + 1);
    if (match) {
      if (*p != '"') return 0;
      size_t o = 0;
      for (p++; *p && *p != '"'; p++) {
        char c = *p;
        if (c == '\\') {
          char e = *++p;
          switch (e) {
            case '"': c = '"'; break; case '\\': c = '\\'; break; case '/': c = '/'; break;
            case 'b': c = '\b'; break; case 'f': c = '\f'; break; case 'n': c = '\n'; break;
            case 'r': c = '\r'; break; case 't': c = '\t'; break;
            case 'u': {
              unsigned v = 0;
              for (int i = 0; i < 4; i++) { char h = *++p; if (!isxdigit((unsigned char)h)) return -1; v = v * 16 + (unsigned)(isdigit((unsigned char)h) ? h - '0' : (tolower((unsigned char)h) - 'a' + 10)); }
              if (v == 0 || v > 0x7f) return -1;   // tokens, ids and URLs are ASCII
              c = (char)v; break;
            }
            default: return -1;
          }
        } else if ((unsigned char)c < 0x20) return -1;
        if (o + 1 >= cap) return -1;
        out[o++] = c;
      }
      if (*p != '"') return -1;
      out[o] = 0;
      return 1;
    }
    p = pvSkipValue(p);
    if (!p) return -1;
    p = pvSkipWs(p);
    if (*p == ',') { p = pvSkipWs(p + 1); continue; }
    if (*p == '}') return 0;
    return -1;
  }
}

// ---------------------------------------------------------------- pairing result
enum PairStatus {
  PAIR_OK = 0,
  PAIR_ERR_INPUT,          // form values invalid (checked before any network)
  PAIR_ERR_WIFI_NO_SSID,   // network not found
  PAIR_ERR_WIFI_AUTH,      // wrong password / join refused
  PAIR_ERR_WIFI_TIMEOUT,   // no IP in time
  PAIR_ERR_TIME,           // no NTP time (TLS cannot check certificates)
  PAIR_ERR_UNREACHABLE,    // DNS / TCP / TLS failure to the server
  PAIR_ERR_CODE_INVALID,   // 404
  PAIR_ERR_CODE_EXPIRED,   // 410 (expired or already used)
  PAIR_ERR_RATE_LIMITED,   // 429
  PAIR_ERR_BAD_REQUEST,    // 400 / 422
  PAIR_ERR_TOKEN_REJECTED, // Wi-Fi-only change: the saved token got 401/403
  PAIR_ERR_SERVER,         // any other status, or 5xx
  PAIR_ERR_BAD_RESPONSE,   // 200 with an unusable body
  PAIR_ERR_STORAGE,        // NVS write failed (old settings kept)
  PAIR_ERR_CLAIM_CLOSED,   // 403: the server does not accept new devices (claim policy / allow-list)
};

inline PairStatus pvPairStatusFromHttp(int code) {
  if (code == 200 || code == 201) return PAIR_OK;
  if (code == 404) return PAIR_ERR_CODE_INVALID;
  if (code == 410) return PAIR_ERR_CODE_EXPIRED;
  if (code == 429) return PAIR_ERR_RATE_LIMITED;
  if (code == 400 || code == 422) return PAIR_ERR_BAD_REQUEST;
  if (code == 403) return PAIR_ERR_CLAIM_CLOSED;
  if (code == 401) return PAIR_ERR_CODE_INVALID;
  if (code < 0) return PAIR_ERR_UNREACHABLE;
  return PAIR_ERR_SERVER;
}

// Short machine name for the page / logs (no values).
inline const char *pvPairStatusName(PairStatus s) {
  switch (s) {
    case PAIR_OK: return "ok";
    case PAIR_ERR_INPUT: return "invalid_input";
    case PAIR_ERR_WIFI_NO_SSID: return "wifi_not_found";
    case PAIR_ERR_WIFI_AUTH: return "wifi_auth_failed";
    case PAIR_ERR_WIFI_TIMEOUT: return "wifi_timeout";
    case PAIR_ERR_TIME: return "no_time";
    case PAIR_ERR_UNREACHABLE: return "server_unreachable";
    case PAIR_ERR_CODE_INVALID: return "code_invalid";
    case PAIR_ERR_CODE_EXPIRED: return "code_expired";
    case PAIR_ERR_RATE_LIMITED: return "rate_limited";
    case PAIR_ERR_BAD_REQUEST: return "bad_request";
    case PAIR_ERR_TOKEN_REJECTED: return "token_rejected";
    case PAIR_ERR_SERVER: return "server_error";
    case PAIR_ERR_BAD_RESPONSE: return "bad_response";
    case PAIR_ERR_STORAGE: return "storage_failed";
    case PAIR_ERR_CLAIM_CLOSED: return "claim_closed";
  }
  return "unknown";
}

struct PairResponse {
  char deviceId[PV_DEVID_MAX + 1];
  char token[PV_TOKEN_MAX + 1];
  char baseUrl[PV_URL_MAX + 1];   // empty = keep the URL used for pairing
  char wsUrl[200];                // empty = derive from baseUrl (+ /v1/devices/stream)
  char tz[PV_TZ_MAX + 1];         // empty = unknown
};

// Parses a 200 body. token and device_id are required; base_url, ws_url and tz are optional but validated when present.
inline PairStatus pvParsePairResponseRaw(const char *json, bool allowHttp, PairResponse &r) {
  memset(&r, 0, sizeof r);
  if (pvJsonGetString(json, "token", r.token, sizeof r.token) != 1 || !pvTokenOk(r.token)) return PAIR_ERR_BAD_RESPONSE;
  if (pvJsonGetString(json, "device_id", r.deviceId, sizeof r.deviceId) != 1 || !pvDeviceIdOk(r.deviceId)) return PAIR_ERR_BAD_RESPONSE;
  char tmp[PV_URL_MAX + 1];
  int k = pvJsonGetString(json, "base_url", tmp, sizeof tmp);
  if (k < 0) return PAIR_ERR_BAD_RESPONSE;
  if (k == 1 && tmp[0] && !pvBaseUrlNormalize(tmp, allowHttp, r.baseUrl, sizeof r.baseUrl)) return PAIR_ERR_BAD_RESPONSE;
  k = pvJsonGetString(json, "ws_url", r.wsUrl, sizeof r.wsUrl);
  if (k < 0 || (k == 1 && r.wsUrl[0] && !pvWsUrlOk(r.wsUrl, allowHttp))) return PAIR_ERR_BAD_RESPONSE;
  k = pvJsonGetString(json, "tz", r.tz, sizeof r.tz);
  if (k < 0 || (k == 1 && r.tz[0] && !pvTzOk(r.tz))) r.tz[0] = 0;   // a bad tz is not fatal
  return PAIR_OK;
}

// On any failure the struct is wiped, so a partly parsed token never lingers in RAM.
inline PairStatus pvParsePairResponse(const char *json, bool allowHttp, PairResponse &r) {
  PairStatus st = pvParsePairResponseRaw(json, allowHttp, r);
  if (st != PAIR_OK) { volatile char *p = (volatile char *)&r; for (size_t i = 0; i < sizeof r; i++) p[i] = 0; }
  return st;
}

// ---------------------------------------------------------------- BOOT-button gestures
// The BOOT button (GPIO0) is also push-to-talk. A normal press starts a turn on press. Holding it:
//   >= 3 s   the turn in progress is dropped (nothing is uploaded)
//   >= 10 s  ring shows "setup" (blue); releasing between 10 s and 25 s reopens the setup portal
//   >= 25 s  ring shows "factory reset" (red); releasing after 25 s erases Wi-Fi, server and token
// GPIO0 is a strapping pin: holding it during power-on/reset enters the ROM download mode instead, so the
// gestures only work while the firmware runs. The mute switch has its own gesture (MuteGesture below).
static const uint32_t GESTURE_SUPPRESS_MS = 3000;
static const uint32_t GESTURE_PORTAL_MS = 10000;
static const uint32_t GESTURE_RESET_MS = 25000;

enum GestureStage { GS_IDLE = 0, GS_PRESSED, GS_SUPPRESS, GS_PORTAL_ARMED, GS_RESET_ARMED };
enum GestureEvent { GE_NONE = 0, GE_SUPPRESS_TURN, GE_PORTAL_ARMED, GE_RESET_ARMED, GE_OPEN_PORTAL, GE_FACTORY_RESET, GE_CANCELLED };

struct Gesture {
  uint8_t stage = GS_IDLE;
  uint32_t t0 = 0;
  // pressed = button down (GPIO0 LOW). Call every 20..100 ms. Returns at most one event per call.
  GestureEvent update(bool pressed, uint32_t nowMs) {
    if (!pressed) {
      uint8_t s = stage; stage = GS_IDLE;
      if (s == GS_RESET_ARMED) return GE_FACTORY_RESET;
      if (s == GS_PORTAL_ARMED) return GE_OPEN_PORTAL;
      if (s == GS_SUPPRESS) return GE_CANCELLED;
      return GE_NONE;
    }
    if (stage == GS_IDLE) { stage = GS_PRESSED; t0 = nowMs; return GE_NONE; }
    uint32_t held = nowMs - t0;
    if (stage == GS_PRESSED && held >= GESTURE_SUPPRESS_MS) { stage = GS_SUPPRESS; return GE_SUPPRESS_TURN; }
    if (stage == GS_SUPPRESS && held >= GESTURE_PORTAL_MS) { stage = GS_PORTAL_ARMED; return GE_PORTAL_ARMED; }
    if (stage == GS_PORTAL_ARMED && held >= GESTURE_RESET_MS) { stage = GS_RESET_ARMED; return GE_RESET_ARMED; }
    return GE_NONE;
  }
  bool holding() const { return stage >= GS_SUPPRESS; }
};

// ---------------------------------------------------------------- mute-switch gestures
// The case switch (GPIO9) is a two-position switch (closed = muted) and BOOT sits inside the case, so the same two
// actions can also be triggered by flipping the mute switch quickly. The switch ALWAYS keeps controlling mute
// (this machine only watches it; it never changes what "muted" means).
//   - a "flip" is a debounced change of the switch position (stable for MUTE_DEBOUNCE_MS);
//   - a burst is a series of flips with less than MUTE_QUIET_MS between them;
//   - 5 flips within 5 s of the burst's first flip  -> ring blinks BLUE  (setup armed)
//   - 10 flips within 10 s of the burst's first flip -> ring blinks RED  (factory reset armed)
//   - confirmation: the armed colour stays on while the switch is left alone; after MUTE_QUIET_MS (3 s) without a
//     flip the armed action runs. Flipping more escalates blue -> red; flipping past 10 (or 10 flips that took
//     longer than 10 s) cancels. Normal use (1-2 flips, or a few slow ones) never arms anything.
static const uint32_t MUTE_DEBOUNCE_MS = 40;
static const uint32_t MUTE_QUIET_MS = 3000;
static const uint8_t MUTE_PORTAL_FLIPS = 5;
static const uint32_t MUTE_PORTAL_WINDOW_MS = 5000;
static const uint8_t MUTE_RESET_FLIPS = 10;
static const uint32_t MUTE_RESET_WINDOW_MS = 10000;

enum MuteGestureArm : uint8_t { MG_NONE = 0, MG_PORTAL, MG_RESET, MG_CANCELLED };

struct MuteGesture {
  bool init = false, stable = false, cand = false;
  uint32_t candSince = 0;
  uint8_t flips = 0;
  uint32_t burstT0 = 0, lastFlip = 0;
  uint8_t arm = MG_NONE;
  // closed = switch in the muted position (GPIO9 LOW). Call every 5..20 ms. Returns at most one event per call:
  // GE_PORTAL_ARMED / GE_RESET_ARMED when the ring should change colour, GE_OPEN_PORTAL / GE_FACTORY_RESET to execute,
  // GE_CANCELLED when an armed pattern was aborted.
  GestureEvent update(bool closed, uint32_t nowMs) {
    if (!init) { init = true; stable = cand = closed; candSince = nowMs; return GE_NONE; }
    // Debounce: a new position counts only after it has been read continuously for MUTE_DEBOUNCE_MS.
    if (closed != cand) { cand = closed; candSince = nowMs; }
    if (cand != stable && (uint32_t)(nowMs - candSince) >= MUTE_DEBOUNCE_MS) {
      stable = cand;
      return onFlip(nowMs);
    }
    if (flips && (uint32_t)(nowMs - lastFlip) >= MUTE_QUIET_MS) {   // burst over: execute what is armed
      uint8_t a = arm; reset();
      if (a == MG_PORTAL) return GE_OPEN_PORTAL;
      if (a == MG_RESET) return GE_FACTORY_RESET;
    }
    return GE_NONE;
  }
  uint8_t armed() const { return arm; }   // MG_PORTAL = blue, MG_RESET = red, else no overlay

 private:
  void reset() { flips = 0; arm = MG_NONE; }
  GestureEvent onFlip(uint32_t nowMs) {
    if (!flips || (uint32_t)(nowMs - lastFlip) >= MUTE_QUIET_MS) { flips = 0; arm = MG_NONE; burstT0 = nowMs; }
    lastFlip = nowMs;
    if (arm == MG_CANCELLED) return GE_NONE;          // aborted burst: ignore until the switch is left alone
    if (flips < 255) flips++;
    uint32_t span = nowMs - burstT0;
    if (flips > MUTE_RESET_FLIPS || (flips == MUTE_RESET_FLIPS && span > MUTE_RESET_WINDOW_MS)) {
      bool was = arm != MG_NONE; arm = MG_CANCELLED;
      return was ? GE_CANCELLED : GE_NONE;
    }
    if (flips == MUTE_RESET_FLIPS) { arm = MG_RESET; return GE_RESET_ARMED; }
    if (flips == MUTE_PORTAL_FLIPS && span <= MUTE_PORTAL_WINDOW_MS) { arm = MG_PORTAL; return GE_PORTAL_ARMED; }
    return GE_NONE;
  }
};

// ---------------------------------------------------------------- setup portal decisions
// Entry: no usable credentials, or the owner asked for it (gesture -> NVS flag -> restart). A long Wi-Fi outage does
// NOT open the portal by itself: a device on a flaky network must not expose an open access point without intent.
inline bool pvShouldEnterPortal(bool haveCreds, bool portalRequested) { return !haveCreds || portalRequested; }

// Leave the portal (restart into normal mode with the old settings) after this much inactivity, but only when
// working credentials exist. Without credentials it stays open.
static const uint32_t PORTAL_IDLE_EXIT_MS = 10UL * 60UL * 1000UL;
inline bool pvPortalShouldExit(bool haveCreds, bool flowBusy, uint32_t nowMs, uint32_t lastActivityMs) {
  return haveCreds && !flowBusy && (uint32_t)(nowMs - lastActivityMs) >= PORTAL_IDLE_EXIT_MS;
}

// What the Save button does. With a pairing code: join, pair, store. Without a code: only allowed when the device is
// already paired (change Wi-Fi only); the saved token is verified against the server before anything is replaced.
enum SaveMode { SAVE_REJECT = 0, SAVE_PAIR, SAVE_WIFI_ONLY };
inline SaveMode pvSaveMode(bool haveCode, bool havePairedToken) {
  if (haveCode) return SAVE_PAIR;
  return havePairedToken ? SAVE_WIFI_ONLY : SAVE_REJECT;
}

// Device with its own claim code: the (locally checked) code is required for every save. Same server as the saved
// one = keep the token and only change the Wi-Fi (falls back to pairing if the server rejects the token); a new or
// first server = pair with that server.
inline SaveMode pvClaimSaveMode(bool havePairedToken, bool sameServer) {
  return (havePairedToken && sameServer) ? SAVE_WIFI_ONLY : SAVE_PAIR;
}
