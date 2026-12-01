# Wake word

The wake word runs on the device with [microWakeWord](https://github.com/kahrendt/microWakeWord) models
(TensorFlow Lite Micro, int8 streaming) on 16 kHz audio features from ESPMicroSpeechFeatures.

## Shipped models

From [esphome/micro-wake-word-models](https://github.com/esphome/micro-wake-word-models), `models/v2`,
commit `40ff33f` (2026-10-01, checked 2026-11-20). Verified in that commit: `LICENSE` is Apache-2.0, and
`NOTICE` and `README.md` state that the license **covers the entire repository, including the trained model
weights (`.tflite`) and their manifests (`.json`), with no separate terms for the model binaries**. Copies of
the upstream `LICENSE` and `NOTICE` are in `models/wakeword/`. The files here are byte-identical to upstream.

| Model | Phrase | Cutoff | Window | Arena | md5 (.tflite) |
|---|---|---|---|---|---|
| `hey_jarvis` (**default**) | "Hey Jarvis" | 0.97 | 5 | 22,860 B | `51038fffe5d120c7aa7892427f4f1b08` |
| `okay_nabu` | "Okay Nabu" | 0.97 | 5 | 26,080 B | `0e1bfbe1a665014bd3e88d1f23f77864` |
| `hey_mycroft` | "Hey Mycroft" | 0.95 | 5 | 23,628 B | `e385f25ddef73071bd0e20eaf3d77db5` |

**Decided (maintainers, 20/11/2026):** `hey_jarvis` is the public default (it replaces `okay_nabu`, decided
at 22:25). `okay_nabu` and `hey_mycroft` stay selectable at build time. A project-owned "Hey Sarandip" model
is being trained separately; it is future work, not shipped and not a default. The server's `WAKE_WORD` /
`WAKE_DISPLAY` default to `hey_jarvis` / `Hey Jarvis`.

Upstream also publishes `alexa`; it is not shipped (a commercial assistant's name).

### Names and trademarks

"Jarvis", "Nabu", "Mycroft" and other wake word names may refer to products, services, characters or works
owned by third parties (for example, J.A.R.V.I.S. is a fictional character from third-party works; Nabu
Casa; the Mycroft project). They are used only to identify what each model detects, as upstream does.
Sarandip is not affiliated with, sponsored or endorsed by their owners, and the Apache License
grants no trademark rights. See `NOTICE`.

## Selecting a model at build time

```bash
pio run                              # hey_jarvis (default)
pio run -e sarandip-s3-okay-nabu     # okay_nabu
pio run -e sarandip-s3-hey-mycroft   # hey_mycroft
```

Or in your own env:

```ini
[env:my-device]
extends = env:sarandip-s3
custom_wake_model = okay_nabu              ; a model in models/wakeword/
; custom_wake_model_dir = /path/to/private ; optional: a directory outside the repo with <name>.tflite + <name>.json
```

`tools/wake_model.py` (a PlatformIO pre-script) reads `<name>.json` (microWakeWord v2 manifest:
`micro.probability_cutoff`, `micro.sliding_window_size`, `micro.tensor_arena_size`), embeds `<name>.tflite`
into flash as `wake_model_tflite[]` (16-byte aligned, generated under `.pio/build/<env>/generated/`), and
defines `WAKE_MODEL_NAME`, `WAKE_MODEL_CUTOFF`, `WAKE_MODEL_WINDOW` and `WAKE_MODEL_ARENA`. The build fails
if the files are missing. Exactly one model is compiled in.

The server's `WAKE_WORD` / `WAKE_DISPLAY` should name the model the device was built with.

## Private or personal models

Keep them outside this repository and point `custom_wake_model_dir` at them from a git-ignored
`platformio_override.ini`. Check the model's license before distributing a binary that contains it.
