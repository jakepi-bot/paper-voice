# Paper Voice

An ESPHome voice satellite for [Home Assistant](https://www.home-assistant.io)
built on the Waveshare **ESP32-S3-ePaper-1.54** board: on-device wake word
(*okay nabu*), streaming STT → LLM → TTS through HA's preferred Assist
pipeline, and the whole conversation state — transcript and reply included —
printed on the 200×200 e-paper face.

No custom server, no cloud service: the device joins HA over the ESPHome API
and shows up as an `assist_satellite` entity.

## What you need

- A Home Assistant instance with the **ESPHome integration** and a working
  **Assist pipeline** (STT + conversation agent + TTS — e.g. faster-whisper,
  any local or cloud LLM, Piper).
- The [ESPHome CLI](https://esphome.io/guides/installing_esphome.html)
  (this repo was built and validated with ESPHome 2026.11.2).
- One Waveshare ESP32-S3-ePaper-1.54 board and a **data** USB-C cable.

## Hardware / BOM

Everything is on the Waveshare board already — the only external parts are a
USB-C cable and optionally a LiPo cell.

| Part | Detail |
|---|---|
| MCU | ESP32-S3PICO-1-N8R8 (8 MB flash, 8 MB octal PSRAM), native USB-Serial-JTAG on the USB-C port |
| Panel | 200×200 SSD1681-class e-paper on SPI2 |
| Codec | ES8311 at I2C address `0x18` — **one codec carries both ends of the conversation**: its DAC drives the amplifier, its ADC reads the analog microphone |
| Amp | NS4150B, enable pin active high |
| Keys | BOOT button (push-to-talk) and PWR button (stop/cancel; hold 2.5 s powers off on battery) |
| Battery | Single-cell LiPo through a 2:1 divider on GPIO4; a latch pin keeps the board powered when unplugged |

### Pin map

| Function | GPIO |
|---|---|
| e-paper SCLK / MOSI / CS / DC / RST / BUSY | 12 / 13 / 11 / 10 / 9 / 8 |
| e-paper controller rail gate (active low) | 6 |
| ES8311 I2C SDA / SCL | 47 / 48 |
| I2S MCLK / BCLK / WS / DOUT (to codec) / DIN (from codec) | 14 / 15 / 38 / 45 / 16 |
| Amplifier enable (active high) | 46 |
| Audio rail gate (active low) | 42 |
| Battery latch (high keeps battery power on) | 17 |
| Battery voltage divider | 4 |
| Push-to-talk key (BOOT) | 0 |
| Stop key (PWR) | 18 |

## Install

1. **Secrets.** Copy `secrets.example.yaml` to `secrets.yaml` next to
   `ha-voice-paper.yaml` and fill in your Wi-Fi credentials, a 32-byte API
   encryption key and an OTA password (the example file shows how to generate
   them). `secrets.yaml` is git-ignored — never commit it.

2. **Compile and upload** over USB-C:

   ```bash
   esphome compile ha-voice-paper.yaml
   esphome upload ha-voice-paper.yaml
   ```

   The board enumerates as the S3's own USB-Serial-JTAG (`303a:1001`) and
   appears as `/dev/ttyACM0`. If nothing shows up, check `dmesg`:
   `device descriptor read/64, error -32` followed by
   `unable to enumerate USB device` means a **charge-only cable** or a weak
   USB supply — not a firmware problem.

   Alternative: `./flash.sh` writes the merged factory image
   (`.esphome/build/paper-voice/build/firmware.factory.bin`) to `0x0` with
   esptool, for a fully blank board.

   Note that `esphome upload` flashes the **last built** binary — it does not
   compile first. Compile, then upload, or you will flash a stale image.

3. **First boot.** The panel shows `BOOT`, then `IDLE` once the unit is on
   Wi-Fi and the API is connected.

4. **Pair with Home Assistant.** The ESPHome integration auto-discovers
   `paper-voice`; accept it and enter the API key from your `secrets.yaml`
   when prompted. After a DHCP lease change, expect a discovery prompt to
   confirm the new address — nothing else breaks.

5. **Pick the pipeline.** The satellite uses HA's *preferred* Assist pipeline
   by default; set your favourite (STT engine, conversation agent, TTS voice)
   in *Settings → Voice assistants*.

### How you talk to it

- **Wake word:** say *"okay nabu"*. The wake word runs on-device
  (micro-wake-word, so no audio leaves the house just to hear its name).
  Say a command within 20 s; the mic closes automatically if you don't.
- **Push-to-talk:** hold the **BOOT** button while you speak, release to end
  the turn.
- **Stop:** press the **PWR** button to cancel the current turn.
- A follow-up turn only starts if *you* started it (wake word or button):
  HA's "continue conversation" behaviour is deliberately refused, because a
  reply ending in "?" reopening the mic in a room with people talking loops
  forever.

## The panel

White sheet, dark ink. On this SSD1681 the framebuffer is inverted from what
you would expect: `Color::BLACK` fills render as paper white and
`Color::WHITE` renders dark, so the display lambda's `bg` constant is BLACK
on purpose.

Layout (widths measured with the bundled DejaVu fonts at the compiled sizes):

| Row | Content | Font |
|---|---|---|
| 0 | `PAPER VOICE` | Bold 11 (74 px) |
| 15 | 12-hour clock (`7:57 AM`) | Bold 32 (`12:00 PM` = 168 px, centred) |
| 56–106 | state word on a solid ink bar, reversed out: `IDLE` / `LISTENING` / `THINKING` / `REPLYING` / `ERROR` | Bold 28 (`LISTENING` = 167 px) |
| 110 / 131 / 152 | heard text, then the reply, wrapped at 19 columns (`ui_text.h`) | Sans 18 |
| 178 | rule | — |
| 182 | battery % and pack voltage left, temperature right | Sans 16 |

E-paper quirks this config works around:

- **A state change forces a full refresh** (`set_full_update_every(1)`
  around the update, then back to 20). A partial refresh leaves the previous
  state word ghosted on the glass. The clock keeps cheap partial updates and
  every 20th refresh is a full one, so residual ghosting resets about every
  ten minutes.
- **No redraw when listening starts.** An e-paper refresh blocks the main
  loop for 0.6 s (partial) to 2.1 s (full), and the microphone is already
  open when listening begins — drawing then eats the first words. Redraws
  happen on transcript, reply, idle and error only.

## Tuning from Home Assistant (no reflash)

| Entity | Default | Effect |
|---|---|---|
| `number.paper_voice_wake_word_threshold` | 95 % (range 70–99) | Wake-word cutoff. The slider % maps to the model's 0–255 cutoff (95 → 242). Lower = triggers on sloppier matches. |
| `number.paper_voice_wake_word_mic_gain` | 2x | Software gain on **both** microphone paths (wake-word and listening). Above ~6x the noise floor starts winning. |

Why 95 % with a 2-frame sliding window: measured in a noisy room, meeting
speech reached a 4-frame sliding average of 0.86 (single-frame max 0.93) and
false-woke the unit at cutoff 85; a genuine *"okay nabu"* peaks at 1.00 on
consecutive frames, so a 2-frame average clears 0.95 while no 2-frame
average of a 0.93-max false hit can. If your room needs it, drop the slider
a few points — the built-in diagnostic logs (below) tell you exactly how
close you are.

`StreamingModel::set_probability_cutoff()` and
`MicrophoneSource::set_gain_factor()` are public APIs, which is what makes
the sliders live. The gain slider addresses the codegen symbol
`microphone_microphonesource_id` (ESPHome's object for the wake-word mic
source, which has no YAML id), so a future ESPHome rename breaks the build
loudly rather than silently doing nothing.

## Local components and diagnostic logs

`components/` holds ESPHome 2026.11.2 copies of `micro_wake_word` and
`microphone` with one addition: 5-second diagnostic summaries —

- `wwdiag`: wake-model probability max, cutoff, frames above 80 % and above
  cutoff — how close a room is to false-waking;
- `micdiag`: raw and post-gain input peaks and clipping percentage.

They are the only reason the local copies exist; nothing in this config
depends on them. To drop them, delete the `external_components:` block and
the `components/` directory. See NOTICE for licence attribution.

## "It worked a few times, then went deaf"

Two upstream failure modes produce exactly that, and both are defended
against here:

1. **`voice_assistant` wedged in `RESPONSE_FINISHED`** (esphome#17090): the
   I2S speaker intermittently never reports "finished", so the assistant
   never returns to idle and every later wake word is detected and ignored
   until reboot. Plausible here because mic and speaker share one
   full-duplex I2S bus.
2. **Stale API subscriber** after a Wi-Fi blip (FutureProofHomes/Satellite1#540).

Defences in this config: `on_end` re-arms the wake-word detector explicitly;
a 10 s watchdog restarts the detector whenever it is stopped and no turn is
running; a second watchdog stops the turn if the panel has said `REPLYING`
for 90 s; and the detector is re-armed on every API reconnect and 3 s after
boot (after an OTA reboot the client can attach before the microphone is
ready and the detector silently never comes up).

Detection quality, separately: inference is faster from internal RAM than
PSRAM, and a slow pass drops audio out of the ring buffer — a miss that
looks random. Hence `prefer_internal_ram: true` and
`ring_buffer_duration: 300ms`.

## Troubleshooting

- **Ghosting / stale state word on the glass** — that is normal e-paper
  behaviour; state changes do a full refresh and every 20th clock refresh is
  full. If it bothers you, lower `full_update_every`.
- **Panel never draws / `Timeout while displaying image!` or
  `es8311.audio_dac is marked FAILED` / `I2C: Recovery failed: SCL is held
  low` at boot** — the power rails are gated (active low) and component setup
  runs microseconds after the `on_boot` lambda that drives them, so both
  rails are still slewing when the panel and codec initialise. The config
  includes the required `delay(200)` after driving the pins (Waveshare's own
  demo waits 50 ms for the same reason). If you rework `on_boot`, keep it.
- **The temperature reading is the ESP32-S3's internal die sensor**, not an
  ambient probe — there is no separate temperature part on this board. It
  reads roughly 15–20 °F over room temperature with Wi-Fi and wake-word
  inference running.
- **`assist_satellite` refuses `announce` / `start_conversation`
  (`supported_features: 0`)** — the assistant must point at a
  `media_player` built on the speaker (`platform: speaker`), not a bare
  `speaker:`. That gives `supported_features: 3` and a real media player for
  TTS.
- **Unit hears its name but ignores the sentence** — that is the
  wake-word-started-at-the-wake-stage problem: when the satellite advertises
  a wake word, HA opens device-initiated pipelines at its own wake-word
  stage, but the phrase is already in the past by then. This config runs the
  detector standalone (`use_wake_word: false`, deliberately not linked to
  `micro_wake_word`) and opens the turn itself at STT.
- **Went deaf** — see the section above; the watchdogs usually fix it within
  10 s. `logger` is at DEBUG on purpose: detection probability and state
  transitions are the only way to tell "went deaf" from "never heard it".
  Drop it back to INFO once your unit is stable.
- **`esphome upload` flashed an old build** — upload does not compile; run
  `esphome compile` first.

## Privacy

The wake word runs entirely on the ESP32-S3; no audio leaves the device
until the wake word is detected or you press the talk button. After that,
audio and transcripts go **only** where your Home Assistant pipeline sends
them — with a fully local pipeline (e.g. faster-whisper + a local LLM +
Piper) the whole conversation stays on your LAN. This repo ships no
credentials, tokens or private endpoints; check `secrets.example.yaml` for
the values you are expected to provide yourself.

## Licence and attribution

- Project code and docs: **MIT** (see LICENSE, NOTICE).
- `components/`: copies of ESPHome 2026.11.2 components (MIT) with diagnostic
  logging added — see NOTICE.
- `fonts/`: DejaVu Sans and DejaVu Sans Bold, under the Bitstream Vera
  licence (see `fonts/LICENSE`).

Not affiliated with Waveshare, the ESPHome project, Nabu Casa or the
Home Assistant project; "okay nabu" is the open-source wake word used by
ESPHome and Home Assistant.
