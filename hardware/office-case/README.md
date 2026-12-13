# Office case

Two versions live here: **v3.3** (plain) and **v3.4-touch** (v3.3 + capacitive volume slider and microphone pad).

## v3.3 (draft)

Cylindrical enclosure, Ø120 × 70 mm, for the ESP32-S3 DevKitC-1 (N16R8), two INMP441 microphones on the top,
a MAX98357A amplifier, a 40 mm 4 Ω speaker behind a side grille, a WS2812B strip under a halo diffuser, a
mute slide switch and a USB-C opening. The side carries the debossed tagline "Capture Serendipity"
(`TXT_ON = false` removes it).

| STL | Part | Suggested filament |
|---|---|---|
| `sarandip_office_case_v3.3_body.stl` | outer shell, top with mic holes and halo window, grille | charcoal PLA |
| `sarandip_office_case_v3.3_base.stl` | base plate: board cradle with side fences, speaker mount, amp bay, switch pocket | charcoal PLA |
| `sarandip_office_case_v3.3_carrier.stl` | LED carrier ring (strip channel) | any colour, it is inside |
| `sarandip_office_case_v3.3_diffuser.stl` | halo diffuser ring | clear PLA, 100% infill |
| `sarandip_office_case_v3.3_cap.stl` | centre cap | charcoal PLA |
| `sarandip_office_case_v3.3_clamp.stl` | clamp bar over the ESP32 module | any |

Source: `source/sarandip_office_case_v3.3.scad`. v3.3 changes only the base: thicker, buttressed board side
fences. Status: CAD-validated (watertight parts, collision tests empty, assembly sweeps clear); this exact
version has not been printed as a whole yet. Print a test before relying on the fits, and report what you find.

Optional touch: the firmware supports a capacitive pad on GPIO14. Copper tape stuck inside the top (under the
cap) works through thin PLA; the threshold may need tuning (`TOUCH_ENTER_PCT` in the firmware).

## v3.4-touch (draft, not printed)

![Office case v3.4-touch](../../docs/images/office-case-v3.4-touch.png)

Exploded view: [`docs/images/office-case-v3.4-touch-exploded.png`](../../docs/images/office-case-v3.4-touch-exploded.png).

v3.4-touch is v3.3 plus two capacitive touch controls. Both are debossed in the plastic and sensed through it
with copper tape placed in shallow inner pockets. `TOUCH_ON = false` in the source gives back the v3.3 geometry.

- **Volume slider**: a "-  <->  +" groove on the front wall, above the speaker grille.
  - Inside, a pocket takes two complementary copper-tape triangles. The wall is left ~1.6 mm thick over the pads.
  - The triangles go to **GPIO1** (DevKitC J3-4) and **GPIO2** (J3-5). Their tails run down two small channels.
  - The firmware reads the slider and the mic pad in the `sarandip-s3-display` build (`-DSARANDIP_TOUCH_PANEL`): tap, hold and swipe; see [`firmware/docs/touch-panel.md`](../../firmware/docs/touch-panel.md).
- **Microphone pad**: a mic glyph on the centre cap, upright when read from the front.
  - Under the cap, a copper-tape annulus (r 5.8–12 mm) goes to **GPIO14 / TOUCH14** (DevKitC J1-20). The firmware already supports this pad.
  - The pad wire passes through a 4 mm hole in the LED carrier.
  - `TOUCH_ENTER_PCT` may need tuning for your PLA thickness.
  - Two cap styles: `cap_ring-variant` (thin ring outline, **recommended**: no wide first-layer bridge) and `cap_dish` (a full 26 mm shallow dish).

| STL | Part |
|---|---|
| `sarandip_office_case_v3.4-touch_body.stl` | outer shell with the slider groove and inner copper pocket |
| `sarandip_office_case_v3.4-touch_cap_ring-variant.stl` | centre cap, mic pad as a ring outline (recommended) |
| `sarandip_office_case_v3.4-touch_cap_dish.stl` | centre cap, mic pad as a shallow dish |
| `sarandip_office_case_v3.4-touch_carrier.stl` | LED carrier with the pad-wire hole |
| base, diffuser, clamp | unchanged: use the v3.3 STLs |

Source: `source/sarandip_office_case_v3.4-touch.scad` (`-D 'MIC_STYLE="ring"'` for the ring cap).

Status: CAD-validated only.
- Parts are watertight, single-body meshes.
- The v3.3 collision tests and the new `hit_touch_inner`, `hit_touch_outer` and `hit_cap_pocket_post` render empty.
- Not printed, and the touch sensitivity through PLA is untested.
- Icons can be filled with paint or a dark PLA inlay (`part="render_inlay"`).
