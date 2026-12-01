# Hardware designs

| Folder | Device | Status |
|---|---|---|
| [`office-case/`](office-case/) | Sarandip office device, Ø120 × 70 mm, halo ring light on top, speaker grille on the side | Draft v3.3, CAD-validated |
| [`office-case/`](office-case/#v34-touch-draft-not-printed) (v3.4-touch) | Office device with a capacitive volume slider on the front and a touch microphone pad on the cap | Draft, CAD-validated, not printed |
| [`home-friday-case/v1.7/`](home-friday-case/v1.7/) | Home device "Friday", same footprint, push button, name on the side | Draft v1.7, CAD-validated |
| [`home-friday-case/v1.7-touch2-experimental/`](home-friday-case/v1.7-touch2-experimental/) | Friday with a touch volume slider and a touch microphone pad on the top cap | Experimental, not printed |
| [`home-gauntlet/`](home-gauntlet/) | Wearable gauntlet-style home device (Meshy-generated base model, CC BY 4.0 — see its `ATTRIBUTION.md`) | v3.2 STLs only, see its README |

All sources are [OpenSCAD](https://openscad.org/) (tested with 2021.01). Each `.scad` file takes
`-D 'part="<name>"'` to export one part, and includes `hit_*` collision tests that must render empty.

```bash
openscad -o body.stl -D 'part="body"' office-case/source/sarandip_office_case_v3.3.scad
```

The text on the cases needs the Pacifico font (SIL OFL 1.1) installed. STLs are print-oriented, in millimetres.

License: see [`LICENSE`](LICENSE) (CERN-OHL-P-2.0). The gauntlet base model also carries a CC BY 4.0 attribution
requirement, see [`home-gauntlet/ATTRIBUTION.md`](home-gauntlet/ATTRIBUTION.md).
