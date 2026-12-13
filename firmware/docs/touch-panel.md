# Touch panel (mic pad + volume slider)

Optional, built with `-DSARANDIP_TOUCH_PANEL` (on in `sarandip-s3-display`). It replaces the single wrist-pad probe on GPIO14
(`touch_test.cpp`) with three pads. Code: `include/touch_panel.h` (every `#define`), `src/touch_panel.cpp`; host test `tools/touch_host_test.cpp`.
The office case v3.4-touch (`hardware/office-case/`) has the slider groove and the mic pad.

## Wiring (copper tape, no resistor, no ground)

| Electrode | GPIO | Channel |
|---|---|---|
| Mic pad | 14 | TOUCH14 |
| Slider "-" | 1 | TOUCH1 |
| Slider "+" | 2 | TOUCH2 |

Do not touch the pads for ~2 s after power-on (the baseline is measured then).

## Behaviour

**Mic pad** (times from the confirmed touch, ~150 ms after contact)
- **Tap** (release before 0.9 s): same policy as the wrist pad: idle -> listen; speaking -> barge-in; listening/thinking/muted -> ignored.
- **Hold 10 s**: toggles the **touch mute** (`TOUCH_PANEL_LONG_MS`). It turns the mic off exactly like the switch: state MUTED, wake word and capture stop, red ring, mute face, mute event to the server.
- Release between 0.9 s and 10 s: nothing. From 1 s the ring (and the screen arc) shows the hold progress.
- **The mute switch (GPIO9) always wins.** While it is closed, touch mute/unmute is refused (red double blink). Touch mute is not stored: after a reboot the mic is on.

**Slider** (the firmware volume 0-100, the same value the server sets; minimum 10 by touch)
- **Tap** one side = +-5, committed only after 300 ms with no contact on the other pad (`TOUCH_PANEL_TAP_DEFER_MS`).
- **Swipe** from one triangle to the other = one +-10 (- to + is up), never two taps. A contact counts for the swipe after 100 ms (`TOUCH_PANEL_SWIPE_SUSTAIN_MS`).
- **Hold** (0.45 s, other pad quiet) = first step +-5, then +-2 every 140 ms, for at most 4 s.
- Both pads starting in the same sample: the larger peak decides; too balanced (< 25%) = ignored.
- One NVS write per gesture, 1.2 s after the last step, followed by a short tone at the new volume (idle only; `-DTOUCH_PANEL_BEEP=0` turns it off).
- The server re-sends `volume` with each config; after a touch change the server value is ignored for 30 min (`TOUCH_PANEL_VOL_HOLD_MS`, 0 = server always wins).

## Detection

Same calibration as the wrist pad: 20 Hz, enter at +8% vs the settled baseline (sign-agnostic), 150 ms sustain, release at 50% of the peak or a
drop of 12 points in 100 ms, slow baseline drift only while |delta| <= 3%, frozen while touched. A "press" longer than 20 s re-baselines.
The slider triangles are smaller than the wrist pad: if taps are missed, lower `TOUCH_PANEL_ENTER_PCT_MINUS/_PLUS`.

## Recalibrating

Build with `-DTOUCH_PANEL_DEBUG=1`: serial prints `[touchdbg]` raw/baseline/delta of the three pads every 250 ms and a `[touchsl]` line for every slider decision
(SWIPE, TAP, HOLD, ignored). Set each pad's enter threshold to about half of its smallest touch peak, and at least 3x the idle noise.

## Priorities

Task `touch`: core 0, priority 1, 4 KB stack, 20 Hz, no PSRAM. Audio (core 1) and I2S are not touched.
