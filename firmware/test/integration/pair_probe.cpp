// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 The Sarandip Casa authors
// Host probe for the pairing contract, driven by pair_contract.sh against a local server (wrangler dev --local).
//   pair_probe request <code> <device_id> <fw>     prints the JSON body the firmware sends
//   pair_probe parse <http_status> <body_file> [allow_http]    maps status/body like the firmware; prints ONLY the result
//                                                   and which fields are present (never the token)
//   pair_probe header <body_file>                   writes "X-Device-Token: ..." / "X-Device-Id: ..." lines to stdout
//                                                   for curl -H @- (used through a pipe, never displayed)
#include "provision.h"
#include <stdio.h>
#include <stdlib.h>

static bool readFile(const char *p, char *buf, size_t cap) {
  FILE *f = fopen(p, "rb"); if (!f) return false;
  size_t n = fread(buf, 1, cap - 1, f); fclose(f); buf[n] = 0; return true;
}

int main(int argc, char **argv) {
  if (argc == 5 && !strcmp(argv[1], "request")) {
    char code[PV_CODE_MAX + 1], body[256];
    if (!pvPairingCodeNormalize(argv[2], code, sizeof code)) { puts("invalid_input"); return 2; }
    if (pvBuildPairRequest(body, sizeof body, code, argv[3], argv[4]) < 0) return 2;
    puts(body); return 0;
  }
  if ((argc == 4 || argc == 5) && !strcmp(argv[1], "parse")) {
    bool allowHttp = argc == 5 && !strcmp(argv[4], "allow_http");
    static char body[4096];
    if (!readFile(argv[3], body, sizeof body)) return 2;
    PairStatus st = pvPairStatusFromHttp(atoi(argv[2]));
    PairResponse r; memset(&r, 0, sizeof r);
    if (st == PAIR_OK) st = pvParsePairResponse(body, allowHttp, r);
    printf("%s device_id=%s token=%s base_url=%s ws_url=%s tz=%s\n", pvPairStatusName(st), r.deviceId,
           r.token[0] ? "set" : "missing", r.baseUrl[0] ? "set" : "missing", r.wsUrl[0] ? "set" : "missing", r.tz);
    return st == PAIR_OK ? 0 : 1;
  }
  if (argc == 3 && !strcmp(argv[1], "header")) {
    static char body[4096];
    if (!readFile(argv[2], body, sizeof body)) return 2;
    PairResponse r;
    if (pvParsePairResponse(body, true, r) != PAIR_OK) return 1;
    printf("X-Device-Token: %s\nX-Device-Id: %s\n", r.token, r.deviceId);
    return 0;
  }
  fprintf(stderr, "usage: see the header of this file\n");
  return 2;
}
