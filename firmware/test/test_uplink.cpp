// SPDX-License-Identifier: Apache-2.0
// Host tests for firmware version compare and HTTPS OTA decision helpers.
#include "uplink.h"

#include <stdio.h>
#include <string.h>

static int g_fail = 0;
static void expect(bool c, const char *m) { if (!c) { fprintf(stderr, "FAIL %s\n", m); g_fail++; } }

int main() {
  expect(cmpFwVersion("0.1.1-dev", "0.1.2-dev") > 0, "0.1.2 is newer than 0.1.1 (suffix ignored)");
  expect(cmpFwVersion("0.1.2-dev", "0.1.2") == 0, "same numeric version");
  expect(cmpFwVersion("0.1.2-dev", "0.1.1-dev") < 0, "older is not applied");
  expect(sha256HexOk("0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"), "64 hex ok");
  expect(!sha256HexOk("xyz"), "short sha rejected");
  expect(otaImageSizeOk(1566352) && !otaImageSizeOk(99) && !otaImageSizeOk(7u * 1024u * 1024u), "size window");
  expect(httpsUrl("https://casa.example.workers.dev") && !httpsUrl("http://casa.example.workers.dev"), "https only");
  const char *base = "https://casa.example.workers.dev";
  expect(otaUrlAllowed(base, "/bloco/ota/image?version=0.1.2-dev"), "relative path on https base");
  expect(otaUrlAllowed(base, "https://casa.example.workers.dev/bloco/ota/image"), "same origin");
  expect(otaUrlAllowed(base, "https://CASA.EXAMPLE.WORKERS.DEV/bloco/ota/image"), "host is case-insensitive");
  expect(!otaUrlAllowed(base, "https://evil.example/bloco/ota/image"), "third-party host refused");
  expect(!otaUrlAllowed(base, "http://casa.example.workers.dev/bloco/ota/image"), "http image refused");
  expect(!otaUrlAllowed(base, "//evil.example/x"), "protocol-relative refused");
  expect(otaShouldApply(true, "0.1.1-dev", "0.1.2-dev", "/bloco/ota/image",
                        "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
                        200000, base), "apply when newer and well-formed");
  expect(!otaShouldApply(false, "0.1.1-dev", "0.1.2-dev", "/bloco/ota/image",
                         "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
                         200000, base), "off unless auto/push");
  expect(!otaShouldApply(true, "0.1.2-dev", "0.1.2-dev", "/bloco/ota/image",
                         "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
                         200000, base), "same version skipped");
  expect(otaSigHexOk("0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
                     "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"), "128 hex sig");
  expect(!otaSigHexOk("abcd"), "short sig rejected");
  if (g_fail) { fprintf(stderr, "%d failed\n", g_fail); return 1; }
  printf("ok test_uplink\n");
  return 0;
}
