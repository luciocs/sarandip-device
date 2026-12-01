// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 The Sarandip Casa authors
#pragma once
// Fase 3.5: when the turn goes over the WebSocket, and when an HTTPS OTA
// image is newer than the one running. HTTP stays the default.

#include <ctype.h>
#include <stdint.h>

static const int TURN_UPLINK_HTTP = 0;
static const int TURN_UPLINK_WS = 1;
static const int TURN_UPLINK_DEFAULT = TURN_UPLINK_HTTP;
static const bool OTA_AUTO_DEFAULT = false;
static const uint32_t OTA_IMAGE_MIN = 100000;
static const uint32_t OTA_IMAGE_MAX = 6u * 1024u * 1024u;

inline bool eqTokU(const char *s, const char *lit) {
  if (!s) return false;
  while (*s == ' ' || *s == '\t') s++;
  while (*lit) {
    if (!*s || tolower((unsigned char)*s) != (unsigned char)*lit) return false;
    s++;
    lit++;
  }
  while (*s == ' ' || *s == '\t') s++;
  return *s == '\0';
}

// false = unknown token; caller keeps the previous value.
inline bool parseTurnUplink(const char *s, int &mode) {
  if (eqTokU(s, "http")) { mode = TURN_UPLINK_HTTP; return true; }
  if (eqTokU(s, "ws")) { mode = TURN_UPLINK_WS; return true; }
  return false;
}

inline bool parseOnOff(const char *s, bool &on) {
  if (eqTokU(s, "on")) { on = true; return true; }
  if (eqTokU(s, "off")) { on = false; return true; }
  return false;
}

inline const char *turnUplinkName(int mode) { return mode == TURN_UPLINK_WS ? "ws" : "http"; }

// Stream only when the flag is ws AND the socket is already up. Otherwise the
// turn is the existing HTTP POST (no double send).
inline bool shouldStreamTurn(int mode, bool wsUp) { return mode == TURN_UPLINK_WS && wsUp; }

inline int parseVerPart(const char *&s) {
  if (!s || *s < '0' || *s > '9') return -1;
  int v = 0;
  while (*s >= '0' && *s <= '9') {
    v = v * 10 + (*s - '0');
    if (v > 1000000) return -1;
    s++;
  }
  return v;
}

// Compare major.minor.patch. A suffix (-dev, -rc1) is ignored. 0 if either side
// is not numeric. >0 means offered is newer.
inline int cmpFwVersion(const char *cur, const char *offered) {
  if (!cur || !offered) return 0;
  for (int i = 0; i < 3; i++) {
    int a = parseVerPart(cur);
    int b = parseVerPart(offered);
    if (a < 0 || b < 0) return 0;
    if (a != b) return b > a ? 1 : -1;   // >0 when offered is newer than current
    if (*cur == '.') cur++;
    if (*offered == '.') offered++;
  }
  return 0;
}

inline bool sha256HexOk(const char *s) {
  if (!s) return false;
  for (int i = 0; i < 64; i++) {
    char c = s[i];
    bool hex = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
    if (!hex) return false;
  }
  return s[64] == '\0';
}

inline bool otaImageSizeOk(uint32_t n) { return n >= OTA_IMAGE_MIN && n <= OTA_IMAGE_MAX; }

inline bool httpsUrl(const char *url) {
  if (!url) return false;
  const char *p = "https://";
  while (*p) { if (*url++ != *p++) return false; }
  return *url != '\0' && *url != '/';
}

inline bool otaHostEnd(char c) { return c == '\0' || c == '/' || c == '?' || c == '#'; }

// Relative paths are on the paired base. Absolute URLs must be https and same
// origin as the paired server (never follow a third-party host).
inline bool otaUrlAllowed(const char *base, const char *url) {
  if (!url || !base) return false;
  if (url[0] == '/') return url[1] != '/' && httpsUrl(base);
  if (!httpsUrl(url) || !httpsUrl(base)) return false;
  const char *uh = url + 8, *bh = base + 8;
  while (!otaHostEnd(*uh) && !otaHostEnd(*bh)) {
    char a = *uh++, b = *bh++;
    if (a >= 'A' && a <= 'Z') a = (char)(a - 'A' + 'a');
    if (b >= 'A' && b <= 'Z') b = (char)(b - 'A' + 'a');
    if (a != b) return false;
  }
  return otaHostEnd(*uh) && otaHostEnd(*bh);
}

inline bool otaSigHexOk(const char *s) {
  if (!s) return false;
  for (int i = 0; i < 128; i++) {
    char c = s[i];
    bool hex = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
    if (!hex) return false;
  }
  return s[128] == '\0';
}

// Apply only when the operator turned it on (or a WS push asked for a check),
// the offered version is newer, the URL is https on the paired host (or a
// path on that host), the sha256 is 64 hex chars, and the size fits the slot.
inline bool otaShouldApply(bool autoOn, const char *current, const char *offered, const char *url, const char *sha, uint32_t size, const char *base) {
  if (!autoOn) return false;
  if (cmpFwVersion(current, offered) <= 0) return false;
  if (!sha256HexOk(sha) || !otaImageSizeOk(size)) return false;
  return otaUrlAllowed(base, url);
}
