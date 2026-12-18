# esp32-bpm

Real-time BPM detector on an ESP32. Learning project and prototype for a larger DJ controller/mixer.

**Start of a new chat: read docs/status.md first** (where we are, what was asked, what is next). Keep it updated.
Scope and stages: docs/roadmap.md. Circuit: docs/circuit.md. Parts on hand: docs/hardware.md. History: docs/log.md.

## About me
New to electronics (frontend web dev background) and to Claude Code. Briefly explain circuit concepts when they come up.
Wants to review and understand what's happening, and not waste credits.

## How to work
- Plain-English plan before code or wiring. One stage at a time; wait for me to confirm it works on hardware.
- You write the code. After each change, summarize what changed per file and why.
- I may edit files myself (e.g. fonts, layout). Re-read before editing; don't revert my changes.
- Terse and simple. Explain decisions only when they matter.
- Wiring/hardware steps: short numbered lists, one connection per line, "X → Y" with exact pins, rows and rails. No extra prose. Say what to leave in place; don't say "remove" loosely.
- No over-engineering, abstractions or extra dependencies.
- Don't assume parts or wiring I haven't confirmed. Check electrical safety before I connect anything to the ESP32.
- Never commit or push unless I say so. At sensible points, remind me and propose a commit message.
- After a stage: add a dated entry to docs/log.md, tick docs/roadmap.md, then suggest a commit.

## Architecture
3.5 mm Tip -> conditioning circuit -> ADC1 GPIO34 -> BPM detection -> SH1106 OLED (I2C 0x3C, SDA 21, SCL 22). Buttons on GPIO25 (range) and 26 (tap). A second jack passes the audio through.
- `bpm_detector.h/.cpp`: no Arduino includes (to be reused on a Teensy 4.1). Sampling code is hardware-specific and lives elsewhere.
- Code: `lib/bpm_detector/` (portable), `src/main.cpp` (sampling, 8 kHz), `src/display.cpp` (screen), `src/buttons.cpp`.
- Sample with `readAudio()`, not `analogRead()` (too slow in some builds; BPM reads high). Check serial `rate` = 8000 after firmware changes.
- Detection: bass/mid/high envelopes -> onsets -> autocorrelation of ~8 s -> smoothing. Target DJ/electronic tempos. Filtering in software.

## Commands
`pio` is not on PATH; use `~/.platformio/penv/bin/pio`.
- Build: `~/.platformio/penv/bin/pio run`
- Claude may upload firmware (`~/.platformio/penv/bin/pio run -t upload`). I handle the wiring and audio sources.
- Check live serial data: `~/.platformio/penv/bin/python tools/serial_check.py /dev/ttyUSB0` (ask me to close Teleplot/monitor first).
- Stop test tones with Ctrl+C (Ctrl+Z leaves them alive).
- Unit-test bpm_detector on the PC: `~/.platformio/penv/bin/pio test -e native`.
- Run the detector on real songs: `tools/fetch_tracks.sh`, then `tools/bench/run.sh`. Do this before and after detector changes.
- `/handoff` (before starting a new chat): update docs, commit, push.
