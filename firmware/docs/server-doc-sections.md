# Firmware facts mirrored in the server package

Status: **applied** to the sibling server package (`../sarandip-casa-server`) on 20/11/2026. Keep both in sync
when one of these facts changes. This firmware package is the source of truth for device setup.

| Fact | Where it is in the server package |
|---|---|
| Wake word default `hey_jarvis` / `Hey Jarvis`, alternatives `okay_nabu`, `hey_mycroft` (labels; the device uses its embedded model) | `wrangler.example.toml`, `AGENT.md` §2, `README.md` Configuration, `PROTOCOL.md` §4-5 examples, tests |
| Owner setup steps live in `docs/device-setup.md` of this package | server `docs/device-setup.md` (server side only + pointer), `AGENT.md` §9, `README.md` Requirements |
| Open setup network, token in NVS without encryption (revoke on the server), factory reset 25 s, NeoPixel LGPL-3.0 approved | server `docs/security.md`, `README.md` Privacy and License, `AGENT.md` §10 |
| Reopen setup / factory reset: mute switch 5 flips in 5 s / 10 flips in 10 s (then 3 s untouched), or BOOT 10 s / 25 s | server `docs/device-setup.md`, `AGENT.md` §9-10 |
| HTTPS OTA from the paired server, no remote wake models | server `docs/device-setup.md`, `docs/security.md`, `PROTOCOL.md` §14 |
| `X-Sarandip-Firmware: <version>` on `GET /bloco/config` and `POST /bloco/turn` | `PROTOCOL.md` §6 request headers |
| `hello` carries `"protocol":"sarandip-ws-1"` | `PROTOCOL.md` (already documented) |
| Device id `sc-` + Wi-Fi MAC (12 hex) | server `docs/device-setup.md`, `AGENT.md` §9 |
