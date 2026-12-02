# Ambient listening (opt-in)

Ambient listening means the device sends speech it was **not** asked to listen to: no wake word, button or touch.
It is off by default, and a stock build cannot do it at all.

## Two opt-ins

1. **The build.** `pio run -e sarandip-s3-ambient` compiles with `-DSARANDIP_AMBIENT_ALLOWED=1`
   (`include/device_profile.h`). Without it every `ambient_listen` / `ambient_enabled` key from a server is ignored
   (`[cfg] ambient locked off in this build`).
2. **The server, per device.** `GET /bloco/config` must say `"ambient_listen": "on"` (or `"ambient_enabled": 1`) for
   this device. Only the exact token `on` opts in. A missing key in a full config, any other value, or an unreachable
   server leaves ambient off. Ambient is never on at boot; the server is asked every 5 minutes and at start.

The open office server ([`sarandip-office-server`](https://github.com/luciocs/sarandip-office-server)) does this per
device and also requires an explicit consent statement from the operator. Any server that follows the protocol can.

## What the device guarantees while it is on

- **Visible indicator.** Whenever ambient is enabled and the device is not muted or paused, the LED ring breathes
  (brighter while it hears speech). `led_brightness` has a floor of 128/255 and `led_disabled` is ignored while ambient is on, so
  the server cannot hide it (`include/ambient_indicator.h`, tested in `test/test_ambient_policy.cpp`).
- **Mute wins.** The mute switch stops capture and the ring shows the muted pattern. Flipping it clears the segment buffer.
- **Pause.** The server can pause the room: a `dropped_paused` / `dropped_muted` answer to a segment, or a `led_state: muted`
  frame over the WebSocket, stops capture and shows the red pause pattern. A silent probe every 60 s asks whether the pause is over.
- **RAM only.** Segments (at most 8 s) live in PSRAM buffers that are cleared after the upload. Nothing is written to flash and no
  audio or transcript is logged. A turn (after the wake word) never leaks into an ambient segment, and the wake phrase is not
  uploaded as ambient.
- **Transport.** `POST /bloco/ambient` over HTTPS with the device token (WAV, 16 kHz mono PCM16). A `401` suspends uploads for
  5 minutes; other `4xx` drop the segment without a retry.

## Before you switch it on

Read the consent and recording-law notes in the office server README. Tell the people in the room, and keep the mute switch reachable.
