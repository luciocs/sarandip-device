# Contributing

Thanks for helping build Sarandip in the open. Firmware fixes, new enclosures, remixes of the cases,
wiring notes, photos of your build, docs and translations are all welcome.

## Contributor License Agreement (CLA)

External contributions need the project's **Contributor License Agreement** before a pull request is merged.
The full text is in [`docs/CLA.md`](docs/CLA.md).

- You keep the copyright to your contribution.
- You grant the maintainers a license to use and relicense it, including under commercial terms in addition
  to the open-source licenses. This keeps the open core and the commercial service compatible.

Until a CLA bot is configured, sign by writing in the pull request:

> I have read `docs/CLA.md` and I agree to the Contributor License Agreement.

## Licenses

- `firmware/` and `docs/`: Apache-2.0 (`LICENSE`).
- `hardware/`: see `hardware/LICENSE`.

By contributing you agree that your contribution is licensed under the license of the folder it touches,
plus the CLA grant.

## Ground rules

- **No secrets.** No Wi-Fi passwords, tokens, API keys, server URLs of real deployments, `secrets.h` or
  `platformio_override.ini`. Private build settings belong in the git-ignored `platformio_override.ini`.
- **No personal data** in examples, tests, photos or STL text. Use fictional names and `example.com`.
- **Privacy invariants hold.** A change that breaks one of these will not be merged:
  - capture starts only after the wake word, the button or the touch pad;
  - ambient listening is off by default (stock builds cannot do it); an ambient-capable build needs the server's opt-in per
    device, keeps the ring visibly lit while it is on and honors mute and pause;
  - the mute switch always wins;
  - no audio or transcripts in logs;
  - no inbound network listener outside the setup portal.
- **Firmware:** run `firmware/tools/run_host_tests.sh` and `pio run`. New behaviour needs host tests.
  Keep the wire protocol compatible with the server's `PROTOCOL.md`; the pairing contract is frozen.
- **Hardware:** change the OpenSCAD source, not only the STL. Export STLs from the source, keep them
  print-oriented, and say in the pull request what you printed and tested (printer, filament, fit).
  Do not add third-party logos or characters.

## Security issues

Do not open a public issue. Use GitHub's private vulnerability reporting on this repository.

## Upstream sync

Some files here are published from the maintainers' working repositories (firmware releases and case versions).
Pull requests are still welcome on any file: accepted changes are merged upstream and come back in the next sync,
so a merged change may reappear with small wording or formatting differences.

## Related repositories

- Office server: https://github.com/luciocs/sarandip-office-server
- Home voice server: https://github.com/luciocs/sarandip-casa-server
