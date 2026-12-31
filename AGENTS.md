# AGENTS.md — paper-voice

ESPHome voice satellite for Home Assistant on the Waveshare
ESP32-S3-ePaper-1.54: on-device wake word, streaming STT → LLM → TTS through
HA's Assist pipeline, conversation state printed on the 200×200 e-paper face.

**Repo class: Public.** ESPHome YAML + local C++ components + fonts. Built and
validated with ESPHome 2026.11.2. Requires a Home Assistant instance with
ESPHome integration and a working Assist pipeline.

## Commands

```bash
# One-time: secrets (never committed)
cp secrets.example.yaml secrets.yaml    # fill Wi-Fi, API encryption key, OTA password

esphome config ha-voice-paper.yaml       # validate configuration
esphome compile ha-voice-paper.yaml      # build firmware (compile first!)
esphome upload ha-voice-paper.yaml       # flashes the LAST built binary
./flash.sh                               # blank-board factory image at 0x0 (after compile)
```

## Project structure

- `ha-voice-paper.yaml` — main ESPHome device config (substitutions, pins, pipelines)
- `secrets.example.yaml` — placeholders for Wi-Fi / API key / OTA password
- `components/` — local ESPHome components (display/audio/UI)
- `fonts/` — bundled fonts with their licences (`fonts/LICENSE`, see `NOTICE`)
- `ui_text.h` — UI strings; `flash.sh` — esptool factory flash helper

## Testing

- No automated host test suite. Validation is `esphome config` and
  `esphome compile` succeeding with ESPHome 2026.11.2; `esphome compile`
  catches YAML/component errors before flashing.
- On device: verify boot (`BOOT` → `IDLE`), Wi-Fi/API connected, wake word
  ("okay nabu"), Assist round-trip, TTS playback and e-paper text rendering.
- Hardware facts (codec ES8311 at 0x18, panel SSD1681-class, pin map) are
  documented in README; don't claim a change works without a device check.

## Conventions

- `secrets.yaml` is git-ignored and must never be committed; keep
  `secrets.example.yaml` free of real values.
- Keep substitutions (`name: paper-voice`, `friendly_name: Paper Voice`)
  stable — Home Assistant entity ids depend on them.
- Pin/board changes belong in README + config together; preserve NOTICE and
  font/component licences when touching `components/` or `fonts/`.
- Releases: tag `vX.Y.Z` + GitHub release attaching `ha-voice-paper.yaml`
  (plus example secrets); OTA password/API key are user-provided.

## Git workflow

- `main` is the source of truth; check `git status --short` and
  `git log @{u}..HEAD`; no force-push. Release identity:
  `jakepi-bot <jakepi-bot@users.noreply.github.com>`.

## Boundaries

- ✅ Always: validate with `esphome config`/`compile` after YAML/component
  edits; update README when wiring/pins/behaviour changes; keep licence
  notices intact.
- ⚠️ Ask first: changing pin map, audio codec config, display driver,
  wake-word model, component interfaces, or ESPHome version baseline.
- 🚫 Never: commit `secrets.yaml`, Wi-Fi/API/OTA secrets, personal hostnames/IPs,
  HA tokens or `.esphome/` build artifacts.

## Gotchas

- `esphome upload` flashes the **last built** binary — always `compile` first,
  or you flash a stale image.
- A charge-only USB-C cable (or weak port) shows up as enumeration errors
  (`device descriptor read/64, error -32`); that is not firmware.
- `flash.sh` expects `.esphome/build/paper-voice/build/firmware.factory.bin`
  from a prior compile; factory image erases NVS.
- Keep the panel awake/partial-refresh quirks in mind — see README's panel notes.
