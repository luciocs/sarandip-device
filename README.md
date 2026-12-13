# Sarandip device: open firmware and open hardware

Sarandip is a small voice device for shared spaces. An ESP32-S3 listens for a wake word on the device,
records only after the wake word, a button or a touch pad, sends the question to **your own** server, and
plays the answer. The server can hand the question to the agent you already use.

This repository holds the parts of Sarandip that are open:

| Folder | What | License |
|---|---|---|
| [`firmware/`](firmware/) | ESP32-S3 firmware (PlatformIO, Arduino core): setup portal, pairing, on-device wake word, push-to-talk, mute switch, touch pad, optional touch volume slider and round display, LED ring, signed HTTPS OTA | Apache-2.0 |
| [`hardware/office-case/`](hardware/office-case/) | Office device enclosure, Ø120 × 70 mm: OpenSCAD source and print-ready STLs (v3.3, and v3.4-touch with a volume slider and mic touch pad) | see [`hardware/LICENSE`](hardware/LICENSE) |
| [`hardware/home-friday-case/`](hardware/home-friday-case/) | Home device enclosure ("Friday"), same electronics, with a push button | see [`hardware/LICENSE`](hardware/LICENSE) |
| [`hardware/home-gauntlet/`](hardware/home-gauntlet/) | Wearable gauntlet-style home device, STLs | [`hardware/LICENSE`](hardware/LICENSE) + CC BY 4.0 attribution ([details](hardware/home-gauntlet/ATTRIBUTION.md)) |
| [`docs/`](docs/) | Diagrams and the Contributor License Agreement | Apache-2.0 |

The servers live in their own repositories (both AGPL-3.0; the wire protocol document is Apache-2.0):

| Repository | For | Role |
|---|---|---|
| [`sarandip-office-server`](https://github.com/luciocs/sarandip-office-server) | Offices | Self-hostable office server: speech in, answer out, to the agent you already use. Optional ambient listening, off by default, with a pluggable decider and no Sarandip filter. |
| [`sarandip-casa-server`](https://github.com/luciocs/sarandip-casa-server) | Home | Home voice server, typically on Cloudflare Workers in your own account. No ambient listening. |

The device protocol (`sarandip-ws-1`) is documented in the home server's [`PROTOCOL.md`](https://github.com/luciocs/sarandip-casa-server/blob/main/PROTOCOL.md). The office server records what it implements in [`docs/PROTOCOL-SUPPORT.md`](https://github.com/luciocs/sarandip-office-server/blob/main/docs/PROTOCOL-SUPPORT.md). You can also write your own server.

### Open core: what is not here

The hosted Sarandip service for offices is a separate, commercial product. It adds the company-context
relevance filter (what is company business and what gets discarded), fleet management for many rooms and
devices, consent and audit tooling, integrations with company knowledge bases, support, and ready-made
hardware. You do not need any of it to build and run the device in this repository with your own server. Optional
ambient listening is part of the open firmware and the open office server; only the filter that decides what is company
business is part of the hosted service.

![Exploded view of the office device](docs/images/office-case-exploded.png)

The v3.4-touch version adds a touch volume slider and a touch microphone pad: [exploded view](docs/images/office-case-v3.4-touch-exploded.png).

## Hardware (bill of materials)

| Part | Notes |
|---|---|
| ESP32-S3 dev board, **N16R8** (16 MB flash, 8 MB octal PSRAM) | e.g. ESP32-S3-DevKitC-1 N16R8 (office case) or a YD-ESP32-S3 N16R8 (home case) |
| 1 or 2 × **INMP441** I²S MEMS microphone (round breakout, bottom port) | the office case has pockets for two |
| **MAX98357A** I²S class-D amplifier breakout | |
| Speaker, **40 mm, 4 Ω, 3 W** | |
| **WS2812B** LED strip (60 LED/m, 10 mm wide) or an 8-LED ring | lives in the LED carrier under the diffuser |
| Small SPDT slide switch | hardware mute, to GND |
| Copper tape (optional) | capacitive touch pad on GPIO14, stuck inside the top |
| M3 screws and heat-set inserts, Dupont jumpers, USB-C cable and 5 V supply | |
| PLA filament: charcoal (body, base, cap), clear (diffuser, 100% infill) | |

### Wiring

| Function | ESP32-S3 GPIO |
|---|---|
| INMP441 SCK / WS / SD | 5 / 6 / 4 (second mic SD on 7, build with `MIC_COUNT=2`; L/R pin sets the channel) |
| MAX98357A BCLK / LRC / DIN / SD | 11 / 10 / 12 / 13 |
| LED data (WS2812B) | 8 |
| Mute switch (closed to GND = muted) | 9 |
| Capacitive touch pad (TOUCH14) | 14 |
| Push-to-talk / setup gestures | 0 (BOOT) |

Microphones and amplifier run from 3V3 / 5V as their breakouts specify. More detail in
[`firmware/README.md`](firmware/README.md).

## Build and flash the firmware

Requires [PlatformIO](https://platformio.org/) 6.1+. The platform version is pinned.

```bash
cd firmware
pio run                              # default build: wake word "Hey Jarvis", 1 mic, 8 LEDs
tools/run_host_tests.sh              # host unit tests, no board needed
pio run -t upload                    # first flash over USB
```

Hardware variants go in a private, git-ignored `firmware/platformio_override.ini`, for example
`-DMIC_COUNT=2 -DRING_LEDS=<number of LEDs you fitted>`. Nothing secret is compiled in: Wi-Fi, server URL and
the device token are entered on the device's setup page (open Wi-Fi `Sarandip-Setup`). Later updates are a
signed HTTPS pull from your paired server. See [`firmware/docs/device-setup.md`](firmware/docs/device-setup.md)
and [`firmware/docs/security.md`](firmware/docs/security.md).

## Print the case

Each case folder has the OpenSCAD source and STLs already oriented for printing. Print the
diffuser in clear PLA at 100% infill; the other parts in PLA with 3 walls and about
15% infill work well on a 0.4 mm nozzle.
Check the README in each case folder before printing; the parts are drafts and are only partly tested.

## Connect it to an agent

The device talks only to the server you pair it with (HTTPS and a WebSocket it opens itself; it never
listens on an inbound port after setup). Use [sarandip-office-server](https://github.com/luciocs/sarandip-office-server)
for an office, or [sarandip-casa-server](https://github.com/luciocs/sarandip-casa-server) at home. Both do
speech-to-text, a spoken answer and a hand-off to the agent you already use: a webhook (for example a Grok Bot
routine or OpenClaw), an OpenAI-compatible API or the Anthropic API. See the protocol links above if you want
to write your own server.

## Privacy by design

- The wake word runs **on the device**. Nothing is sent before the wake word, the button or a touch.
- **Ambient listening is opt-in, and off by default.** A stock firmware build cannot do it. An ambient-capable
  build (`sarandip-s3-ambient`) does it only after your server opts that device in — the open
  [office server](https://github.com/luciocs/sarandip-office-server) supports this — shows it on the LED ring the
  whole time, and stops for the mute switch and for a pause ([details](firmware/docs/ambient.md)). The home
  server does not offer ambient listening.
- The **mute switch** is a physical switch read by the firmware; when it is closed, no audio is captured.
- No secrets in the firmware image; the device token can be revoked on the server.
- Updates are HTTPS, same-origin, SHA-256 checked, ECDSA-signed when a public key is compiled in, with rollback.
- The open server logs no audio and no transcripts.

Because the code is open, anyone can check these claims.

## Contributing

Contributions are welcome: firmware, new enclosures, remixes of the cases, docs and translations.
Read [`CONTRIBUTING.md`](CONTRIBUTING.md). External contributions need the
[Contributor License Agreement](docs/CLA.md).

## Trademarks

"Sarandip" and its logo are not licensed under the open licenses in this repository. See
[`TRADEMARKS.md`](TRADEMARKS.md). Wake word names such as "Jarvis" belong to their owners
(see [`firmware/NOTICE`](firmware/NOTICE)).
