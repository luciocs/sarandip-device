# Sarandip Casa: device firmware

Firmware for the Sarandip Casa voice device: an ESP32-S3 with an INMP441 microphone, a MAX98357A amplifier,
an 8-LED ring, a push-to-talk button, an optional capacitive wrist pad and a hardware mute switch. The wake
word runs on the device; after the wake word, the button, or a touch on the wrist pad, the device sends the
question to **your own** Sarandip Casa voice server
(Cloudflare Worker, separate repository) and plays the answer.

License: **Apache-2.0** (see `LICENSE` and `NOTICE`). The server lives in its own repository under its own license.

## What is in this firmware

| Area | Behaviour |
|---|---|
| Setup | Captive portal on the open Wi-Fi network `Sarandip-Setup` (see `docs/device-setup.md`). No secrets are compiled in. |
| Pairing | The setup page checks the device's own code (printed card, stored in NVS per device, kept on factory reset), then `POST {server}/v1/devices/pair` to the server the owner typed; that server enrolls the device on first use. Devices without their own code use a single-use code from the server. See `docs/claim-code.md`. |
| Credentials | Wi-Fi, server URL and token in NVS, written atomically (two slots and a pointer). |
| Wake word | On-device microWakeWord model chosen at build time; public default `hey_jarvis` ("Hey Jarvis"); `okay_nabu` and `hey_mycroft` selectable (see `docs/wake-word.md`). |
| Listening | Only after the wake word, the button, or the wrist pad (when fitted). Ambient listening is **off**: a stock build ignores every server key, and an ambient-capable build (`sarandip-s3-ambient`) listens only after the server opts that device in, with the ring always lit (see `docs/ambient.md`). |
| Mute | Two-position switch on GPIO9 (closed = muted) stops all capture. Flipped quickly it also reopens setup or factory-resets (mute keeps working). |
| Display and touch (optional) | Build `sarandip-s3-display`: a round GC9A01 screen with an animated face that mirrors the ring (listening dots, thinking dots, a mouth that follows the reply audio, optional smile from a server emotion tag), and a touch panel (mic pad: tap to talk, hold 10 s for touch mute; volume slider: tap, hold, swipe). See `docs/display-gc9a01.md` and `docs/touch-panel.md`. |
| Updates | **HTTPS OTA** from the paired Casa server (`GET /bloco/ota`), after a first USB flash of an OTA-capable image. See `docs/security.md`. |

## Wrist pad

A capacitive pad on **GPIO14 / TOUCH14** can start a turn. Confirmed on a closed-case
build (0.1.5-dev, 22/11/2026):

- Idle (not speaking): same as the BOOT button (`trigger: button`).
- While the device is speaking: barge-in (stops playback, then listens).
- Already listening or thinking, or muted: the press is ignored.
- Enter threshold **+8%** vs the settled baseline. Release: 50% of the peak, or a drop of 12 counts
  in 100 ms. The baseline is frozen until the delta is within 3%.

Serial `t` simulates a press; `p` plays a short test tone (interrupt it with `t` or the pad).

## Design decisions (20/11/2026)

- The setup network `Sarandip-Setup` is **open** (no WPA2).
- The public default wake word is **`hey_jarvis`** ("Hey Jarvis", decided 22:32, replacing `okay_nabu`);
  `okay_nabu` and `hey_mycroft` stay selectable at build time. A future "Hey Sarandip" model is being trained
  separately; it is not shipped and not a default.
- The device token is kept in NVS **without encryption** (no eFuse, no flash encryption); the mitigation is
  revoking the device on the server.
- Factory reset is holding BOOT for **25 seconds**.
- Adafruit NeoPixel (**LGPL-3.0**) is approved as a dependency.

## Hardware

ESP32-S3 with 16 MB flash and octal PSRAM (e.g. ESP32-S3-DevKitC-1 N16R8).

| Function | GPIO |
|---|---|
| BOOT button (push-to-talk, setup and reset gestures) | 0 |
| Capacitive wrist pad (ESP32-S3 TOUCH14; starts a listen, barges speech) | 14 |
| LED ring (WS2812, 8 LEDs; some builds use 11) | 8 |
| Mute switch (to GND = muted) | 9 |
| INMP441 SCK / WS / SD | 5 / 6 / 4 (optional 2nd mic SD on 7 with `MIC_COUNT=2`) |
| MAX98357A BCLK / LRC / DIN / SD | 11 / 10 / 12 / 13 |
| Touch slider "-" / "+" (`sarandip-s3-display` only) | 1 / 2 |
| GC9A01 display SCL / SDA / DC / CS / RST (`sarandip-s3-display` only) | 18 / 17 / 16 / 15 / 21 |

## Build

Requires PlatformIO (6.1+). The platform is pinned in `platformio.ini`.

```bash
pio run                                   # default env: sarandip-s3, wake word hey_jarvis
pio run -e sarandip-s3-okay-nabu          # same firmware, wake word okay_nabu
pio run -e sarandip-s3-hey-mycroft        # same firmware, wake word hey_mycroft
pio run -e sarandip-s3-display            # round GC9A01 display + touch panel (mic pad, volume slider)
pio run -e sarandip-s3-dev-http           # development only: also accepts http:// servers (local wrangler dev)
tools/run_host_tests.sh                   # host unit tests (g++), no board needed
```

Build options (`build_flags` in a private `platformio_override.ini`, which is git-ignored):

| Flag | Default | Meaning |
|---|---|---|
| `SARANDIP_DEFAULT_BASE_URL` | empty | Prefills the "Server URL" field on the setup page (`https://...`). |
| `SARANDIP_SETUP_SSID_SUFFIX` | off | Appends `-XXXX` (last MAC bytes) to `Sarandip-Setup`, to tell devices apart. |
| `SARANDIP_SETUP_AP_PASSWORD` | off (open) | Private builds only: WPA2 for the setup network. Project builds stay open (decided). |
| `RING_LEDS`, `MIC_COUNT` | 8, 1 | Hardware variants. |
| `RING_PALETTE_YELLOW`, `RING_PALETTE_LEGACY` | off (blue) | LED palette. Default is Friday-style blue uniform fill (no green). Yellow is an optional accent variant; `LEGACY` restores the old comet + green speaking. See `include/ring_palette.h`. |
| `custom_wake_model` / `custom_wake_model_dir` | `hey_jarvis` | Wake word model (see `docs/wake-word.md`). |

## Flashing (owner, over USB) and OTA

The first OTA-capable image is still a USB flash by the owner (there is no inbound ArduinoOTA listener).
Later updates are an HTTPS pull from the device's own paired server: `GET /bloco/ota` then the app image
at the signed URL, SHA-256 (and ECDSA P-256 when the official public key is compiled in). The bootloader
already uses dual `app0`/`app1` slots (`default_16MB.csv`, 6.25 MB each, plenty for a ~1.6 MB app) and
application rollback: a new image is marked valid only after a successful `GET /bloco/config` or WebSocket
`hello_ack`. A failed boot rolls back.

`pio run -t upload --upload-port /dev/ttyACM0`, or `esptool` with the files in `.pio/build/<env>/`.

The combined `firmware.factory.bin` includes a 0xFF gap over the NVS region (0x9000–0xE000). Writing it
at offset 0 **wipes Wi-Fi and the pairing token**, even without `--erase-all`. To keep NVS, flash the
parts that changed and skip that gap, e.g.

```
esptool --chip esp32s3 --port /dev/cu.usbmodem101 --before default-reset --after no-reset write-flash \
  0x0 bootloader.bin 0x8000 partitions.bin 0xe000 boot_app0.bin 0x10000 firmware.bin
```

If the board is already on `default_16MB.csv` (every Casa 0.1.x image so far), an app-only write is enough:

```
esptool --chip esp32s3 --port /dev/cu.usbmodem101 --before default-reset --after no-reset write-flash 0x10000 firmware.bin
```

Use `--erase-all` and a factory image only on a board that ran other firmware, or when you intend a factory reset.

## Using the device

- **First boot:** the ring breathes blue and the device opens `Sarandip-Setup`. Follow `docs/device-setup.md`.
- **Push-to-talk:** press BOOT, speak, release.
- **BOOT held at runtime** (BOOT is inside the case; the mute-switch gesture below does the same from outside):

| Hold | Ring | On release |
|---|---|---|
| 3 s or more | - | the current question is dropped (nothing uploaded) |
| 10 s | blinking **blue** | the setup page reopens (current settings kept until new ones are verified) |
| 25 s | blinking **red** | **factory reset**: Wi-Fi, server URL and token are erased, then setup opens |

- **Mute switch on the case** (the usual way, since BOOT is inside the case). The switch keeps muting as
  always (closed = muted); flipping it quickly also works as a gesture:

| Flip the mute switch | Ring | Then |
|---|---|---|
| 5 times within 5 s | blinking **blue** | leave it alone 3 s: the setup page reopens |
| 10 times within 10 s | blinking **red** (after blue) | leave it alone 3 s: **factory reset** |
| an 11th time, or 10 flips taking over 10 s | ring back to normal | cancelled, nothing happens |

  These mute-switch and BOOT gestures also work while the setup portal is already open; the ring still
  blinks blue (setup) or red (factory reset) on arm.
  Each flip must be a clean position change (debounced 40 ms); flips more than 3 s apart start over, so
  muting and unmuting (1-2 flips) never triggers anything. With 6-9 flips the result is still "setup".

  Releasing before the threshold does nothing more. Holding BOOT while powering on enters the ESP32 ROM
  download mode instead (BOOT is a strapping pin), so the gestures only work while the firmware runs.

- **Ring:** white spinner = booting; off (or dim white, server setting) = idle; dim red (server setting) = muted;
  slow red blink = paused by the server; blue comet = listening; purple pulse = thinking; green = speaking;
  red blink = error; one amber LED blinking = server unreachable; slow dim purple = waiting for a late answer.
  In setup mode: blue breathing = waiting, blue spinner = connecting/pairing, green = saved, amber blink = error.

## Memory (build estimate, not measured on a board)

`pio run -e sarandip-s3` (pioarduino 55.03.312-1, Arduino core 3.3.x, IDF 5.5):

| | Used | Of |
|---|---|---|
| Static RAM (DRAM .data + .bss) | 70,436 B (21.5 %) | 327,680 B |
| Flash (app) | 1,546,091 B (23.6 %) | 6,553,600 B (app slot) |

Other envs (same RAM): `sarandip-s3-okay-nabu` 1,554,107 B, `sarandip-s3-hey-mycroft` 1,551,095 B,
`sarandip-s3-dev-http` 1,546,107 B of flash.

The setup portal runs only before the microphone, wake word, WebSocket and TLS tasks start, and the device
restarts when it leaves setup, so the portal never shares the heap with the two TLS sessions. Its buffers are
allocated on demand and wiped. **Free heap at runtime has not been measured on a board yet** (see GAPS).

## Security notes

See `docs/security.md`: NVS is not encrypted by decision (the token is readable by someone with physical USB
access; revoke it on the server), HTTPS OTA from the paired server only, no secrets in the image, the token and Wi-Fi password are never printed on serial.

## Docs

- `docs/device-setup.md` - setup page, pairing, gestures, troubleshooting.
- `docs/wake-word.md` - model licenses and how to select or add a model.
- `docs/security.md` - credential storage, NVS encryption evaluation, HTTPS OTA policy.
- `docs/server-doc-sections.md` - proposed firmware sections for the server's `AGENT.md` and `README.md`.
- `test/integration/pair_contract.sh` - pairing contract test against a local copy of the server.
