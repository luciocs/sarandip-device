#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Builds a per-device NVS image that holds only the device claim code (include/claim_code.h).

Flash it at the NVS offset together with the app. Writing it REPLACES the whole NVS partition, so it also erases the
saved Wi-Fi, server and token (same effect as a factory reset), but leaves the claim code in place:

  esptool --chip esp32s3 --port PORT write-flash 0x9000 claim-nvs.bin 0x10000 firmware.bin

Offsets/size match default_16MB.csv (nvs at 0x9000, 0x5000 bytes). The code is read from --code, or asked for without
echo, or generated with --new (printed once, so it can be put on the card). The image and the code are per device and
private: never commit them. Requires: pip install esp-idf-nvs-partition-gen
"""
import argparse
import csv
import getpass
import os
import secrets
import subprocess
import sys
import tempfile

ALPHABET = "0123456789ABCDEFGHJKMNPQRSTVWXYZ"   # same as the server's pairing codes
NVS_SIZE = 0x5000
NAMESPACE = "sc_claim"


def normalize(raw: str) -> str:
    s = "".join(ch for ch in raw.upper() if ch not in " -\t\r\n").replace("O", "0")
    if len(s) != 8 or any(ch not in ALPHABET for ch in s):
        raise ValueError("the code must be 8 characters of 0-9 A-Z without I L O U (dashes and spaces are ignored)")
    return s


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("-o", "--out", required=True, help="output image, e.g. claim-nvs.bin")
    g = ap.add_mutually_exclusive_group()
    g.add_argument("--code", help="claim code (XXXX-XXXX). Omit to be asked without echo")
    g.add_argument("--new", action="store_true", help="generate a new random code and print it once")
    ap.add_argument("--size", default=hex(NVS_SIZE), help="NVS partition size (default 0x5000)")
    a = ap.parse_args()

    if a.new:
        code = "".join(secrets.choice(ALPHABET) for _ in range(8))
        print(f"New claim code (put it on the card; it is not stored anywhere else): {code[:4]}-{code[4:]}")
    else:
        try:
            code = normalize(a.code if a.code else getpass.getpass("Claim code: "))
        except ValueError as e:
            print(f"error: {e}", file=sys.stderr)
            return 2

    with tempfile.TemporaryDirectory() as td:
        path = os.path.join(td, "claim.csv")
        with open(path, "w", newline="") as f:
            w = csv.writer(f)
            w.writerow(["key", "type", "encoding", "value"])
            w.writerow([NAMESPACE, "namespace", "", ""])
            w.writerow(["code", "data", "string", code])
            w.writerow(["fails", "data", "u8", "0"])
        r = subprocess.run(
            [sys.executable, "-m", "esp_idf_nvs_partition_gen", "generate", path, a.out, a.size],
            stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True,
        )
        os.remove(path)
    if r.returncode != 0:
        print("error: esp-idf-nvs-partition-gen failed (pip install esp-idf-nvs-partition-gen)", file=sys.stderr)
        print(r.stderr.replace(code, "<code>"), file=sys.stderr)
        return 1
    print(f"wrote {a.out} ({os.path.getsize(a.out)} bytes) for namespace {NAMESPACE}; flash it at 0x9000")
    return 0


if __name__ == "__main__":
    sys.exit(main())
