# Device setup (captive portal)

This file is the **source of truth** for device setup. The server package (`../sarandip-casa-server/docs/device-setup.md`)
keeps only the server side (pairing codes, status, revocation) and points here.

Decided 20/11/2026: open setup network; public wake word "Hey Jarvis" (`hey_jarvis`; `okay_nabu` / `hey_mycroft` selectable); token in NVS without
encryption, mitigated by server-side revocation; factory reset at 25 seconds (BOOT) or 10 mute-switch flips.
See `docs/security.md`.

## For the owner

You need:
- your Sarandip Casa server running (see the server's `AGENT.md` or README);
- the **device code** printed on the card that came with the device (format `XXXX-XXXX`). The device checks it
  itself (see `docs/claim-code.md`), so any server you deploy accepts it without issuing a code first. A device
  without its own code (a DIY build that was never provisioned) uses a **pairing code** from your server instead
  (single use, valid 10 minutes by default);
- your home Wi-Fi name and password. **2.4 GHz only**: the ESP32-S3 does not support 5 GHz.

1. **Power the device.** On first boot, or when it has no saved settings, the ring **breathes blue** and the
   device opens its own **open** Wi-Fi network **`Sarandip-Setup`** (no password; some builds add `-XXXX`).
2. **Join `Sarandip-Setup` from your phone or computer.** The setup page opens by itself. If it does not, open a
   browser at **`http://192.168.4.1`**. If your phone says "no internet, stay connected?", answer yes.
3. **On the setup page:**
   - pick your Wi-Fi from the list (reload the page to scan again) or type its name;
   - type the Wi-Fi password (leave empty for an open network);
   - type the **device code** from the card, or the server's pairing code on a device without one (case, spaces and
     dashes do not matter);
   - **Server URL** (under "Advanced"): your server address, `https://...`. It may already be filled in by
     your build or by the previous pairing;
   - tap **Save**.
4. The page follows the progress: joining Wi-Fi, getting the time, pairing, saving. On success the ring turns
   **green**, the page says "Saved", and the device restarts and connects. On error the ring blinks **amber**,
   the page shows the reason, and setup stays open so you can fix it and try again:

   | Message | What to do |
   |---|---|
   | Wrong Wi-Fi password / Could not join the Wi-Fi network | Check the password, that the network is 2.4 GHz and in range. |
   | No internet time (NTP) | The Wi-Fi has no internet access. |
   | Wrong code (checked by the device) | Typo. After 5 wrong codes the device waits 30 s, then 60 s, 120 s ... up to 1 hour per try, also across restarts. |
   | This server is not accepting new devices | The server already has a device, or `CLAIM_DEVICE_IDS` does not list this device id (shown at the top of the setup page). |
   | Pairing code not found | Typo, a code from another server, or (device code) this device id was claimed on that server with another code or another device secret. |
   | Pairing code expired or already used | Ask for a new code. |
   | Too many attempts | Wait a few minutes (the server limits pairing attempts). |
   | Server not reachable / Server error | Check the Server URL and that the server is deployed. |

5. **Test it:** say the wake word (default "Hey Jarvis") and ask "what time is it?". If the device has a wrist pad, a touch while idle should also start a listen; a touch while it is speaking should interrupt and listen.

**Reopen setup** (new Wi-Fi, new server or new owner), with the device running:
- **flip the mute switch 5 times within about 5 seconds**; the ring blinks **blue**; leave the switch alone
  for 3 seconds and setup opens; or
- (BOOT, inside the case) **hold BOOT for about 10 seconds** until the ring blinks blue, then release.

The device keeps its current settings until new
ones are verified. On a device with its own code, the code is required for **every** change. Keeping the same
server URL only changes the Wi-Fi: the device checks that its saved token still works on the new network (and
pairs again with its code if the server rejects the token). On a device without its own code, leave the pairing
code empty to only change the Wi-Fi.
If nobody uses the setup page for 10 minutes and the device already has working settings, it leaves setup
and restarts with the old settings.

**Factory reset:**
- **flip the mute switch 10 times within about 10 seconds**; the ring turns from blue to blinking **red**;
  leave the switch alone for 3 seconds; or
- (BOOT, inside the case) hold BOOT for about **25 seconds** (decided) until the ring blinks **red**, then release.

These gestures also work while the setup portal is already open (the ring still goes red or blue on arm).

Wi-Fi, server URL and token are erased and setup opens. The device code (and the device secret, see
`docs/claim-code.md`) are kept, so the same card works again. To cancel a mute-switch gesture, flip once more after
the ring turns red (an 11th flip); the ring returns to normal. Revoke the device on the server too
(`POST /v1/admin/devices/revoke`) if you are giving it away.

Holding BOOT while plugging in the device starts the chip's USB download mode instead of the firmware; unplug
and plug it again without holding the button.

**Privacy reminders:**
- The device listens only after the wake word, the BOOT button, or the wrist pad (when fitted). Ambient listening is off: stock builds never do it; an ambient-capable build does it only when the server opts the device in, and then the ring stays lit (`docs/ambient.md`). A pad touch while the device is speaking barges in (stops playback, then listens). While muted, a touch does nothing.
- The mute switch stops all capture, also while you use it for the setup gestures (closed = muted, always).
- During setup the microphone, the wake word and the server connection are off.
- The setup network exists only while setup mode is open.

## Implementation notes (firmware)

### Entering setup
- **No valid settings** in NVS (first boot, after a factory reset, or both NVS slots unreadable).
- **BOOT gesture** at runtime: release between 10 s and 25 s sets a one-shot NVS flag and restarts; the next
  boot opens setup before anything else starts. Release after 25 s performs the factory reset.
  Any hold of 3 s or more drops the turn in progress, so a gesture never uploads audio.
- **Not** on a long Wi-Fi outage: a device on a flaky network keeps retrying and never exposes the setup
  network without the owner's action.
- **Mute-switch gesture** at runtime (`MuteGesture` in `include/provision.h`, polled every 10 ms). The switch
  keeps controlling mute exactly as before; the gesture only watches it.
  - Debounce: a position counts only after 40 ms stable (contact bounce and short glitches are ignored).
  - Burst: flips less than 3 s apart. Setup armed (blue) at the 5th flip if it came within 5 s of the
    first; reset armed (red) at the 10th flip within 10 s. More flips escalate blue to red.
  - Confirmation: the armed colour shows while the switch is left alone; after 3 s without a flip the armed
    action runs (same path as BOOT: NVS flag + restart, or factory reset).
  - Cancel: an 11th flip, or 10 flips that took more than 10 s. A cancelled burst ignores further flips
    until the switch rests 3 s.
  - Normal use never arms anything: 1-2 flips, 4 quick flips, or 5 flips spread over more than 5 s.
  - Numbers: the maintainers' proposal (5 in ~5 s, 10 in ~10 s) kept as is. The 3 s quiet confirmation was added so
    the colour is always visible before anything runs and so 10 flips are not mistaken for 5.
  - Side effect, by design: each flip mutes or unmutes; 5 flips leave the device in the opposite state
    (irrelevant, it restarts into setup), 10 flips leave it as it was.
  - Gestures run in normal mode; inside the setup page they are not needed.

### Setup mode
- Runs from `setup()` **before** the microphone, wake word, WebSocket and TLS tasks start; it never returns
  (it restarts on success, on idle timeout, and after the factory reset).
- Wi-Fi `AP_STA`: SoftAP `Sarandip-Setup` on 192.168.4.1, channel 1, at most 2 clients. **Open** (decided
  20/11/2026; `-DSARANDIP_SETUP_AP_PASSWORD` exists only for private builds). Optional SSID suffix with `-DSARANDIP_SETUP_SSID_SUFFIX`.
- DNS answers every name with 192.168.4.1 (TTL 1 s).
- HTTP on port 80: `/` (single self-contained page, English, no external assets), `/state`, `/scan`,
  `/save` (POST form). Captive-portal probes are redirected (302) to the page: Android `/generate_204`,
  `/gen_204`; Apple `/hotspot-detect.html`, `/library/test/success.html`; Windows `/connecttest.txt`,
  `/ncsi.txt`, `/redirect`, `/fwlink`; Firefox `/canonical.html`, `/success.txt`; anything else too.
- Idle exit after 10 minutes without requests, only when valid settings already exist.

### Save flow
1. Validate: SSID 1-32 bytes, password empty or 8-63 printable / 64 hex, pairing code `[A-Z0-9-]{4,32}` after
   removing spaces and upper-casing, server URL `https://` host[:port][/path] (http only in the dev build).
   Device with its own code (`sc_claim`): the typed code must match it (constant-time compare, lockout after 5
   wrong codes), before any network; `/save` answers `403 code_invalid`, `429 locked` (`retry_s`) or
   `400 code_required`. Same URL as the saved one and already paired = Wi-Fi-only path; otherwise pair.
2. Join the Wi-Fi (25 s; wrong password and "network not found" are reported separately).
3. NTP (TLS needs the time).
4. With a code: `POST {server}/v1/devices/pair` `{"pairing_code","device_id","fw_version"}` over TLS
   (public CA bundle). `device_id` is `sc-` + the Wi-Fi MAC (12 hex), never secret. A device-code pairing adds
   `"claim":"device"` and `"device_secret"` (see `docs/claim-code.md`).
   `200` -> `{device_id, token, base_url, ws_url, tz}`; `404` invalid code, `410` expired or used,
   `403` the server does not accept new devices (claim closed), `429` too many attempts, `400` bad request,
   other -> server error.
   `base_url` from the server replaces the typed URL; `ws_url` is used for the WebSocket.
   Without a code (Wi-Fi change only, already paired): `GET {base}/bloco/config` with the saved token must
   return `200` before anything is saved.
5. Commit atomically (below), report "done", restart after 5 s.

Known edge: the server invalidates the previous token as soon as a re-pair succeeds. If the device then
loses power before the commit finishes, it boots with the old (now revoked) token, gets `401`, and the owner
must reopen setup and use a new code. The window is a few milliseconds.

### Credentials in NVS
- Namespace `sc_cred`: `active` (`a` or `b`) and `portal` (one-shot flag). Slots `sc_cred_a` / `sc_cred_b`
  hold `ssid`, `pass`, `base`, `ws`, `tz`, `dev`, `token` and finally `ok`.
- Commit: erase the inactive slot, write all fields, write `ok` last, read everything back and compare, then
  flip `active`. A power cut at any step leaves the previous slot active (covered by 40 simulated cut points
  in `test/test_cred_store.cpp`). Load falls back to the other slot if the active one is incomplete.
- Factory reset erases both slots, the pointer and the runtime settings namespace `sc_srd`. It does not touch
  `sc_claim` (device code, device secret, wrong-code counter).
- The server URL comes only from pairing; a `sarandip_base` key in `/bloco/config` is ignored.
- NVS is **not encrypted** (decided 20/11/2026; no eFuse, no flash encryption). Mitigation for a lost or
  stolen device: revoke it on the server (see `docs/security.md`).

### Logging
Serial shows only states and "set"/"missing" for secrets. The Wi-Fi password, pairing code and token are
never printed; buffers that held them are wiped after use.

### Memory
Static RAM 70,436 B / Flash 1,546,091 B (build estimate). The portal allocates its HTTP buffers on demand and
runs alone before TLS. **Free heap during setup and during normal use with two TLS sessions still has to be
measured on a board.**
