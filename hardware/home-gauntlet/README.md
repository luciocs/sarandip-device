# Home gauntlet case v3.2

A voice device shaped as an armored gauntlet that stands on its cuff, palm towards the room, with the halo light
ring and speaker in the palm. It uses the same electronics as the home case: an ESP32-S3 N16R8 board, an INMP441
microphone, a MAX98357A amplifier, a thin 40 mm speaker, a WS2812B LED ring and a push button. It runs the
firmware in [`../../firmware`](../../firmware) (for example `-DRING_LEDS=11 -DMIC_COUNT=1`).

**Attribution:** the outer shell geometry is derived from a model created with Meshy, licensed under
CC BY 4.0. See [`ATTRIBUTION.md`](ATTRIBUTION.md).

## Parts (`v3.2/stl/`, print-oriented, mm)

| STL | Size (mm) | Notes |
|---|---|---|
| `gauntlet_v3.2_hand_palm.stl` | 179.3 × 167.3 × 60.3 | fingers, thumb, palm light well and posts; tree supports needed |
| `gauntlet_v3.2_hand_back.stl` | 126.8 × 122.1 × 41.0 | back half of the hand; 2 printed pins + 3 M3×8 screws join it to the palm half |
| `gauntlet_v3.2_cuff.stl` | 103.3 × 91.9 × 62.0 | cuff with mic holes and the rear USB-C opening; may need supports at the amp shelf / USB port |
| `gauntlet_v3.2_lid.stl` | 93.3 × 81.9 × 38.7 | bottom lid carrying the board cradle and the button; any colour |
| `gauntlet_v3.2_cradle_ears.stl` | 77.0 × 77.4 × 7.9 | speaker cradle with 3 screw ears |
| `gauntlet_v3.2_diffuser.stl` | 67 × 67 × 4.6 | clear PLA, 100% infill, lip down |
| `gauntlet_v3.2_carrier.stl` | 67.2 × 67.4 × 13 | LED ring carrier, floor down |
| `gauntlet_v3.2_clamp.stl` | 10 × 54 × 5.2 | clamp bar over the ESP32 module |
| `gauntlet_v3.2_pin_print_x2.stl` | 3 × 3 × 9 | print two |

Suggested filament: red PLA for the shell parts, clear PLA for the diffuser, anything for the internal parts.
Everything fits a 220 × 220 × 250 mm bed.

## Hardware

- M3 heat-set inserts (Ø4.5 × 5.5 hole): 14.
- M3×8 cap head ×6 (cradle 3, hand halves 3), M3×8 countersunk ×3 (lid), M3×16 cap head ×3 (hand to cuff),
  plus 2 for the clamp.
- 4 self-adhesive felt or EVA pads, Ø10 × 1 mm.

## Status

Draft. The meshes are watertight, single-body and collision-checked against the electronics. The finger creases
have a few tiny self-intersecting faces; slicers repair them ("repair mesh" if your slicer warns). Check supports
in the slicer before a long print. Wiring is the same as the home case (see the top-level README).
