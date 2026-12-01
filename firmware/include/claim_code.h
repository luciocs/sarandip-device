// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 The Sarandip Casa authors
#pragma once
// On-device claim code (host-testable through the Kv interface).
//
// Each device can carry its own claim code (the code printed on the card in the box). It is provisioned per device
// at flash time (an NVS image, tools/make_claim_nvs.py) or once over USB serial ("!claim XXXX-XXXX"), never compiled
// into the shared firmware. The setup portal checks the typed code against it locally, so whoever configures the
// device proves they hold the device and its card. The device then sends the same code to the server the owner
// chose, with "claim":"device", and that server may enroll it on first use (see the server PROTOCOL.md §2.2).
//
// Layout: NVS namespace "sc_claim" (separate from the credential namespaces):
//   code   8 characters, normalized (see pvClaimNormalize)
//   fails  wrong codes typed in a row (portal lockout survives a restart)
//   dsec   device secret: 64 hex characters generated on the device the first time it pairs with its code. Sent
//          only over TLS with the code ("device_secret"); the server keeps its hash and asks for it on every re-pair,
//          so the printed code alone (read from the card, or sniffed on the open setup network) cannot re-pair this
//          device id from another machine. Never shown on Serial or the setup page.
// Factory reset (credsFactoryReset) does NOT touch this namespace. Only a full flash erase (or writing a 0xFF image
// over NVS, such as firmware.factory.bin at offset 0) removes it; then provision it again.
// The code is never written to Serial.
#include "cred_store.h"

#include <stdint.h>
#include <string.h>

static const char *const CLAIM_NS = "sc_claim";
static const size_t CLAIM_LEN = 8;
// Same alphabet and rules as the server's pairing codes (Crockford-style: no I L O U; 'O' is read as zero).
static const char *const CLAIM_ALPHABET = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";

// Upper-cases, drops spaces and hyphens, maps O to 0. Valid = exactly 8 characters of CLAIM_ALPHABET.
inline bool pvClaimNormalize(const char *in, char *out, size_t cap) {
  if (!in || !out || cap < CLAIM_LEN + 1) return false;
  size_t n = 0;
  for (const char *p = in; *p; p++) {
    char c = *p;
    if (c == ' ' || c == '-' || c == '\t' || c == '\r' || c == '\n') continue;
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    if (c == 'O') c = '0';
    if (!strchr(CLAIM_ALPHABET, c) || c == 0) { out[0] = 0; return false; }
    if (n >= CLAIM_LEN) { out[0] = 0; return false; }
    out[n++] = c;
  }
  out[n] = 0;
  if (n != CLAIM_LEN) { out[0] = 0; return false; }
  return true;
}

// Constant time over the fixed length (both inputs normalized, CLAIM_LEN characters).
inline bool pvClaimEqual(const char *a, const char *b) {
  if (!a || !b || strlen(a) != CLAIM_LEN || strlen(b) != CLAIM_LEN) return false;
  uint8_t d = 0;
  for (size_t i = 0; i < CLAIM_LEN; i++) d |= (uint8_t)(a[i] ^ b[i]);
  return d == 0;
}

// Loads the provisioned code (normalized). False = this device has no claim code (legacy behaviour).
inline bool claimLoad(Kv &kv, char *out, size_t cap) {
  char raw[24];
  if (!kv.getStr(CLAIM_NS, "code", raw, sizeof raw)) { if (cap) out[0] = 0; return false; }
  bool ok = pvClaimNormalize(raw, out, cap);
  memset(raw, 0, sizeof raw);
  return ok;
}

enum ClaimSetResult { CLAIM_SET_OK = 0, CLAIM_SET_SAME, CLAIM_SET_INVALID, CLAIM_SET_EXISTS, CLAIM_SET_STORAGE };
// Write-once: a device that already has a (different) code keeps it. Changing it needs a USB re-provision of NVS.
inline ClaimSetResult claimProvision(Kv &kv, const char *typed) {
  char norm[CLAIM_LEN + 1], cur[CLAIM_LEN + 1];
  if (!pvClaimNormalize(typed, norm, sizeof norm)) return CLAIM_SET_INVALID;
  if (claimLoad(kv, cur, sizeof cur)) {
    bool same = pvClaimEqual(cur, norm);
    memset(cur, 0, sizeof cur); memset(norm, 0, sizeof norm);
    return same ? CLAIM_SET_SAME : CLAIM_SET_EXISTS;
  }
  bool ok = kv.setStr(CLAIM_NS, "code", norm) && kv.setU8(CLAIM_NS, "fails", 0);
  char back[CLAIM_LEN + 1];
  ok = ok && claimLoad(kv, back, sizeof back) && pvClaimEqual(back, norm);
  memset(back, 0, sizeof back); memset(norm, 0, sizeof norm);
  return ok ? CLAIM_SET_OK : CLAIM_SET_STORAGE;
}

// Loads the device secret, creating it (64 hex characters from `rnd`) the first time. False only if NVS fails.
static const size_t CLAIM_SECRET_HEX = 64;
inline bool claimDeviceSecret(Kv &kv, char *out, size_t cap, void (*rnd)(uint8_t *buf, size_t len)) {
  if (!out || cap < CLAIM_SECRET_HEX + 1 || !rnd) return false;
  if (kv.getStr(CLAIM_NS, "dsec", out, cap) && strlen(out) == CLAIM_SECRET_HEX) {
    bool hex = true;
    for (size_t i = 0; i < CLAIM_SECRET_HEX; i++) { char c = out[i]; if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) hex = false; }
    if (hex) return true;
  }
  uint8_t b[CLAIM_SECRET_HEX / 2];
  rnd(b, sizeof b);
  static const char *const H = "0123456789abcdef";
  for (size_t i = 0; i < sizeof b; i++) { out[2 * i] = H[b[i] >> 4]; out[2 * i + 1] = H[b[i] & 15]; }
  out[CLAIM_SECRET_HEX] = 0;
  memset(b, 0, sizeof b);
  char back[CLAIM_SECRET_HEX + 1];
  bool ok = kv.setStr(CLAIM_NS, "dsec", out) && kv.getStr(CLAIM_NS, "dsec", back, sizeof back) && !strcmp(back, out);
  memset(back, 0, sizeof back);
  if (!ok) memset(out, 0, cap);
  return ok;
}

// ---------------------------------------------------------------- wrong-code lockout (setup portal)
// 5 free attempts, then 30 s, 60 s, 120 s ... doubling up to 1 hour per further wrong code. The counter is kept in
// NVS, so restarting the device does not reset it; after a restart the lock (if any) starts again from boot.
// With 32^8 (about 10^12) possible codes this makes guessing at the setup page impractical.
static const uint8_t CLAIM_FREE_TRIES = 5;
static const uint32_t CLAIM_LOCK_BASE_MS = 30UL * 1000UL;
static const uint32_t CLAIM_LOCK_MAX_MS = 60UL * 60UL * 1000UL;

inline uint32_t pvClaimLockMs(uint8_t fails) {
  if (fails < CLAIM_FREE_TRIES) return 0;
  uint32_t ms = CLAIM_LOCK_BASE_MS;
  for (uint8_t i = CLAIM_FREE_TRIES; i < fails && ms < CLAIM_LOCK_MAX_MS; i++) ms *= 2;
  return ms > CLAIM_LOCK_MAX_MS ? CLAIM_LOCK_MAX_MS : ms;
}

struct ClaimGuard {
  uint8_t fails = 0;
  uint32_t lockedFrom = 0, lockMs = 0;
  void begin(Kv &kv, uint32_t nowMs) {
    uint8_t f = 0;
    fails = kv.getU8(CLAIM_NS, "fails", f) ? f : 0;
    lockedFrom = nowMs; lockMs = pvClaimLockMs(fails);
  }
  // Milliseconds until the next attempt is allowed (0 = allowed now).
  uint32_t waitMs(uint32_t nowMs) const {
    if (!lockMs) return 0;
    uint32_t el = nowMs - lockedFrom;
    return el >= lockMs ? 0 : lockMs - el;
  }
  // Checks a typed code. Counts and persists failures. Returns true only for the right code while not locked.
  bool check(Kv &kv, const char *stored, const char *typed, uint32_t nowMs) {
    if (waitMs(nowMs)) return false;
    char norm[CLAIM_LEN + 1];
    bool ok = pvClaimNormalize(typed, norm, sizeof norm) && pvClaimEqual(stored, norm);
    memset(norm, 0, sizeof norm);
    if (ok) {
      if (fails) kv.setU8(CLAIM_NS, "fails", 0);
      fails = 0; lockMs = 0;
      return true;
    }
    if (fails < 255) fails++;
    kv.setU8(CLAIM_NS, "fails", fails);
    lockedFrom = nowMs; lockMs = pvClaimLockMs(fails);
    return false;
  }
};
