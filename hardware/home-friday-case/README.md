# Home case "Friday"

Same Ø120 × 70 mm family as the office case, built for a YD-ESP32-S3 (N16R8) board, with a 12 mm push button,
two INMP441 microphones, a thin 40 mm speaker, a MAX98357A amplifier and a halo ring light. The side carries the
assistant's name in a script font; change `NAME` in the source to use your own.

## v1.7 (`v1.7/`)

| STL | Part | Suggested filament |
|---|---|---|
| `friday_v1.7_body.stl` | shell with grille, mic holes, halo window, name | charcoal PLA |
| `friday_v1.7_base.stl` | base: board cradle with reinforced side fences, amp bay, button niche | any opaque PLA |
| `friday_v1.7_carrier.stl` | LED carrier | any |
| `friday_v1.7_diffuser.stl` | halo diffuser | clear PLA, 100% infill |
| `friday_v1.7_cap.stl` | centre cap | charcoal PLA |
| `friday_v1.7_clamp.stl` | clamp bar over the module | any |

Status: draft, CAD-validated with the collision tests in the source. Button dimensions are provisional.

## v1.7-touch2, experimental (`v1.7-touch2-experimental/`)

Adds touch controls on top of v1.7. Not printed or tested yet.

- **Volume slider** on the front wall above the grille: a debossed "− ⟷ +" band with an inner pocket for two
  complementary copper-tape triangles (GPIO1 and GPIO2, read as a ratio). The firmware reads them as two pads (tap, hold, swipe) with `-DSARANDIP_TOUCH_PANEL`; see `firmware/docs/touch-panel.md`.
- **Microphone pad** in the centre of the top cap: a shallow dish (or a thin ring outline, recommended for
  printing) with a microphone icon, and a copper-tape ring pocket underneath, wired to GPIO14. The current
  firmware already supports this pad (touch to talk, touch to interrupt).
- Replace body, cap and carrier from v1.7 with the ones here; base, diffuser and clamp stay v1.7.

| STL | Part |
|---|---|
| `friday_v1.7-touch2_body.stl` | body with the slider band |
| `friday_v1.7-touch2_cap_ring-variant.stl` | cap with a thin ring outline (recommended) |
| `friday_v1.7-touch2_cap_dish.stl` | cap with a full shallow dish (needs a ~26 mm bridge when printed top down) |
| `friday_v1.7-touch2_carrier.stl` | carrier with a 4 mm wire hole for the pad |

The PLA over the copper is 0.8 to 1.6 mm thick, so these areas are more fragile and touch sensitivity through
the plastic still needs calibration.
