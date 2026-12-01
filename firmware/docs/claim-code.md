# Device code (on-device claim)

The code on the card that comes with a device lives **on the device**, not on a server. The device's setup page
checks it locally, so whoever configures the device proves they hold the device and its card. The server URL that
person types is then the device's server, and that server enrolls the device on first use. Any owner can run their
own server (this project's open-source server) without asking anyone for a code.

## Storage
- NVS namespace `sc_claim`, separate from the credential namespaces:
  - `code`: the 8-character code (`0-9 A-Z` without `I L O U`; `O` reads as `0`; dashes and spaces ignored),
    the same format as the server's pairing codes;
  - `dsec`: the device secret, 64 hex characters from the hardware RNG, created the first time the device pairs
    with its code;
  - `fails`: wrong codes typed in a row (lockout counter).
- The factory reset gesture (10 mute-switch flips or BOOT 25 s) erases Wi-Fi, server and token only. `sc_claim`
  stays, so the same card keeps working, and the device secret stays, so the device can re-pair on its server.
- A full flash erase, or writing an image with a 0xFF gap over NVS (`firmware.factory.bin` at offset 0), removes
  it. Provision it again (below). A device that lost its device secret must be forgotten on its server first
  (`DELETE /v1/admin/claims`, see the server's `PROTOCOL.md`).
- The code is **never** compiled into the firmware and never written to Serial or the setup page. A device
  without `sc_claim` behaves as before (pairing codes issued by the server).

## Provisioning (per device, over USB)
Either, at flash time (also erases the saved Wi-Fi, server and token, like a factory reset):

```
pip install esp-idf-nvs-partition-gen
python3 tools/make_claim_nvs.py -o claim-nvs.bin          # asks for the code without echo; --new makes one
esptool --chip esp32s3 --port PORT --before default-reset --after hard-reset write-flash \
  0x0 bootloader.bin 0x8000 partitions.bin 0x9000 claim-nvs.bin 0xe000 boot_app0.bin 0x10000 firmware.bin
```

Offsets are for `default_16MB.csv` (NVS at `0x9000`, `0x5000` bytes). Keep `claim-nvs.bin` private and delete
it after flashing; never commit it.

Or, on a device already running this firmware, over the USB serial console (115200), write-once:

```
!claim XXXX-XXXX     -> [claim] stored | already set (same code) | refused: a different code is already set
!claim?              -> [claim] device code present | missing
```

Changing a code that is already set needs the NVS image above.

## Setup page
- With a device code, the code field is required for every save (pair, new server, or Wi-Fi only).
- Wrong codes: 5 free tries, then a wait of 30 s, 60 s, 120 s ... up to 1 hour per further try. The counter is in
  NVS, so a restart does not reset it. 32^8 (about 10^12) codes make guessing impractical.
- Same server URL as the saved one: keep the token, only change the Wi-Fi (pair again with the code if the
  server rejects the token). New URL: pair with that server.

## Pairing request
`POST {server}/v1/devices/pair` with `{"pairing_code":"<code>","device_id":"sc-…","fw_version":"…",
"claim":"device","device_secret":"<64 hex>"}` over TLS.

- A server that has an admin-issued code equal to this code (for example a printed claim code issued with
  `POST /v1/admin/pairing-codes {"permanent":true}`) pairs as before; the extra fields are ignored.
- Otherwise the server may **claim** the device: it stores a salted PBKDF2 verifier of `device_id:code` and the
  SHA-256 of `device_secret`, then issues a token. Later re-pairs of that device id need both the same code and
  the same device secret, so the code alone (read from the card, or seen on the open setup network) cannot re-pair
  it from another machine.
- Who may claim is the server's policy (`CLAIM_MODE`, `CLAIM_DEVICE_IDS`): by default only the first device of a
  fresh server. A refusal is `403 claim_closed`, shown on the setup page.
