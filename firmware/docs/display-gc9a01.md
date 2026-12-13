# Round display (GC9A01, 1.28", 240x240)

Optional. Build with `pio run -e sarandip-s3-display` (flags `-DSARANDIP_DISPLAY -DSARANDIP_TOUCH_PANEL`, library LovyanGFX 1.3.1).
Without `-DSARANDIP_DISPLAY` every display call is an empty inline function and the module is not linked.
Code: `include/face_display.h`, `include/face_render.h` (renderer, no Arduino, host-tested), `src/face_display.cpp` (driver).

## Wiring (7-pin module, 3.3 V; follow the silkscreen names, the physical order varies)

| Module pin | GPIO | Notes |
|---|---|---|
| VCC | 3V3 | 3.3 V module: never 5 V on the signals |
| GND | GND | |
| SCL (clock) | 18 | SPI3 through the GPIO matrix |
| SDA (MOSI) | 17 | |
| DC | 16 | |
| CS | 15 | |
| RST | 21 | |
| BL (only if your module has it) | 38 | build with `-DDISPLAY_TFT_BL=38` |

Already used and avoided: 0 (BOOT), 1/2 (touch slider), 4-7 (mics), 8 (LED ring), 9 (mute), 10-13 (amplifier), 14 (mic touch pad), 48 (onboard LED).
Avoided by rule: 26-37 (flash / octal PSRAM), 3/45/46 (strapping), 19/20 (USB), 43/44 (UART0). GPIO15/16 are the optional 32 kHz crystal pins: check your board has no crystal fitted.

Build options: `DISPLAY_TFT_SCLK/MOSI/DC/CS/RST/BL`, `DISPLAY_TFT_SPI_HZ` (27 MHz), `DISPLAY_TFT_INVERT` (1; set 0 if colours look negative),
`DISPLAY_TFT_BGR` (0; set 1 if red and blue are swapped), `DISPLAY_TFT_ROTATION` (2 = 180 deg, 0..3), `DISPLAY_FPS` (20).

## What the screen shows (it mirrors the LED ring state and uses the same palette: blue by default, amber with `-DRING_PALETTE_YELLOW`)

| State | Screen |
|---|---|
| boot | light arc turning |
| idle | calm animated eyes (no pupils) with random blinks and glances; dim ring |
| idle with ambient listening on | same, with the ring breathing (5.5 s), stronger while speech is captured. This is the privacy indicator, like the LED ring |
| room paused by the server | eyes closed, dim red ring blinking |
| listening | eyes + 5 soft dots under them that follow the microphone level (`DISPLAY_LISTEN_STYLE` 2, default; 0 = mic icon, 1 = breathing eyes, 3 = "ear" ripples + timer ring) |
| thinking | eyes glancing up left/right and three dots with a travelling highlight (1.35 s per pass) |
| speaking | eyes + a mouth that opens with the real playback level, with a soft-knee cap on the opening (`DISPLAY_SPEAK_STYLE` 1, default; 0 = bars, 2 = equalizer, 3 = ripples) |
| muted | red ring, eyes closed, crossed microphone. Shown only when the mic is really off (switch closed or touch mute) |
| error | red dashed ring, worried eyes, "!" |

The "server unreachable / 401" orange dot is off on the screen by default (`-DDISPLAY_NOSERVER_DOT=1` brings it back); the LED ring still shows it.

Idle logo: the public build has none. A private build can add `include/private/display_logo.h` (git-ignored; defines `DISPLAY_LOGO_ALPHA`, `DISPLAY_LOGO_W`,
`DISPLAY_LOGO_H`) and build with `-DSARANDIP_DISPLAY_IDLE_LOGO`; idle then alternates between the logo and the eyes. Do not commit third-party logos.

## Smile (reply emotion)

The device receives no reply text. The speaking face smiles for ~4.5 s when the server tags the reply:
- WebSocket: `{"type":"emotion","value":"happy","ms":4000}`, or `"emotion"` / `"mood"` on `tts_start`;
- HTTP: header `X-Sarandip-Emotion: happy`;
- if `tts_start` carries a short `"text"` / `"caption"`, a keyword match (thanks, glad, haha, obrigado...) in `include/emotion.h` (host test `test/test_emotion.cpp`).

These fields are optional and ignored by older firmware; the open servers do not send them yet.

## Serial

`d` steps through every face (bench test; after the last one it goes back to live). `e` makes the next spoken reply smile.

## How it stays out of the audio path

One task (core 0, priority 1, like the LED task) owns SPI3. Microphone and speaker run on core 1; I2S is not touched. No frame buffer and no PSRAM:
the scene is compared with the last one drawn and only the 30x30 tiles that changed are rendered into two internal DMA buffers (~5.8 KB each).
A static face costs no CPU. The playback level is the RMS of the reply PCM (before the volume gain), read 120 ms late to match the I2S DMA depth.

## LED ring on display builds

The screen is the main light, so the ring runs at 33% of its level (50% while muted, so mute stays obvious), with deterministic rounding,
hysteresis and a floor of 1 (a lit channel never goes dark, so the ambient indicator stays visible). The ring is only re-sent when a pixel changes.
Temporal dithering was tried first and made the low levels flicker. Options: `DISPLAY_LED_SCALE`, `DISPLAY_LED_SCALE_MUTE`, `DISPLAY_LED_MIN`, `DISPLAY_LED_HYST`.

## Host preview

`tools/face_host_test.cpp` runs the same renderer on a PC and writes the frames; `tools/make_face_preview.py` turns them into an MP4 and a contact sheet:

```bash
c++ -std=c++17 -O2 -Iinclude tools/face_host_test.cpp -o /tmp/face && /tmp/face /tmp/frames && python3 tools/make_face_preview.py /tmp/frames /tmp/out
```
