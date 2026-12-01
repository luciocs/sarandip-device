# Security notes (firmware)

## Design decisions (20/11/2026)

1. **Setup network is open.** `Sarandip-Setup` has no WPA2 password in project builds.
2. **Public default wake word is `hey_jarvis` ("Hey Jarvis")** (decided 22:32, replacing `okay_nabu`, decided 22:25).
   `okay_nabu` and `hey_mycroft` remain build-time alternatives. A "Hey Sarandip" model is future work.
3. **Device token (and Wi-Fi password) in NVS without encryption.** No eFuse burning and no flash encryption.
   Mitigation: revoke the device on the server.
4. **Factory reset** is holding BOOT for **25 seconds** (inside the case), or 10 quick mute-switch flips.
   Setup also reopens with 5 quick mute-switch flips (added 20/11/2026 22:28).
5. **Adafruit NeoPixel (LGPL-3.0)** is approved as a build dependency.

## What the device holds
- The **device token** (from pairing), the Wi-Fi SSID and password, the server URL, the WebSocket URL, the
  time zone and the device id. No API keys, no account data, nothing compiled into the image.
- The token is sent only over TLS (`X-Device-Token`) to the paired server, validated against the ESP-IDF
  public CA bundle. `http://` servers are refused unless the firmware is built with `SARANDIP_ALLOW_HTTP`
  (development env only).
- The server URL is fixed by pairing; the server cannot redirect the token elsewhere (`sarandip_base` in
  `/bloco/config` is ignored).
- The setup page checks the device's own code (when provisioned) before doing anything, with a lockout after 5
  wrong codes (30 s doubling to 1 hour, kept across restarts). See `docs/claim-code.md`.
- Serial logs show "set"/"missing" for secrets, never the values. Buffers that held the Wi-Fi password, the
  pairing code or the token in the setup flow are wiped after use.

## NVS encryption: evaluated, not enabled (decided)
- The prebuilt Arduino-ESP32 libraries used by this build are compiled without `CONFIG_NVS_ENCRYPTION`.
  Enabling it requires rebuilding the framework (`custom_sdkconfig`) **and** a key protected by the chip:
  - either **flash encryption** (burns eFuses; in release mode it is permanent and blocks plain USB
    reflashing; in development mode it still burns eFuses and limits the number of plain reflashes), or
  - an **HMAC key in eFuse** (`CONFIG_NVS_SEC_KEY_PROTECT_USING_HMAC`), which burns an eFuse key block once.
- Both are **irreversible changes to the chip** and conflict with "the owner reflashes over USB". Decided
  (20/11/2026): not enabled; no eFuse is burned and flash encryption stays off.
- **Accepted consequence:** someone with physical access and a USB cable can read the flash and obtain the Wi-Fi
  password and the device token. Mitigations: the token is per device and can be revoked on the server
  (`POST /v1/admin/devices/revoke`, or re-pairing the same `device_id` invalidates the previous token);
  factory reset erases both credential slots before giving the device away.

## Setup network (open, decided)
- Open (no WPA2) by decision of 20/11/2026, so the owner can join without a printed password. It exists only while setup mode is open,
  accepts at most 2 clients, and setup mode opens only on first boot, after a factory reset, or on the
  owner's gesture: 5 quick mute-switch flips or BOOT held 10 s (never automatically on a Wi-Fi outage). During setup the microphone is off.
- On an open setup network, a nearby attacker who joins at the same time could see the Wi-Fi password and the
  pairing code in clear (plain HTTP inside the AP). This risk is accepted: the window is short and the
  pairing code is single use and short-lived. Project builds do not set `SARANDIP_SETUP_AP_PASSWORD`; the
  flag remains only for private builds that want WPA2.
- The **device code** printed on the card is permanent, so on the open setup network it can be seen in clear
  too. On its own it is not enough to take the device over on its server: re-pairing a claimed device also needs
  the device secret, which never leaves the device except over TLS to the server (`docs/claim-code.md`). It is
  enough to configure the device if someone also has the device in hand, which is the point of the code.
  Open option (not decided): use the device code as the setup network's WPA2 password.

## HTTPS OTA
- There is no inbound OTA listener: no ArduinoOTA, no mDNS service, no local HTTP update server waiting on the LAN.
- The device may pull an **app** image (not a factory bundle) from its own paired Casa server over HTTPS, using the
  device token: `GET /bloco/ota` then the URL in the manifest. The URL must be on that same host. The image is
  checked for size, SHA-256, and (unless built with `-DOTA_ALLOW_UNSIGNED=1`) an ECDSA P-256 signature from the
  official key whose public half lives in `include/ota_pubkey.h`. The private key is not in this repository.
- Dual app slots (`default_16MB.csv`) plus bootloader rollback are used. The new image is marked valid only after
  a successful config fetch or WebSocket `hello_ack`. A crash or boot loop before that rolls back.
- OTA does not start while the device is speaking, listening or thinking (only idle or muted).
- A USB flash of `firmware.factory.bin` at offset 0 overwrites the 0xFF-padded NVS gap and wipes credentials.
  Prefer the split `write-flash` of bootloader, partitions, otadata and app, or an app-only write at 0x10000.

## Reporting
Report vulnerabilities privately to the maintainers (see the server repository's security contact), not in
public issues.
