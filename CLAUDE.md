# esp32-bpm

Real-time BPM detector on an ESP32. Learning project and prototype for a larger DJ controller/mixer.
Scope and stages: docs/roadmap.md. Circuit: docs/circuit.md. Parts on hand: docs/hardware.md. History: docs/log.md.

## About me
New to electronics (frontend web dev background). Briefly explain circuit concepts when they come up.

## How to work
- Plain-English plan before code or wiring. One stage at a time; wait for me to confirm it works on hardware.
- You write the code. After each change, summarize what changed per file and why.
- I may edit files myself (e.g. fonts, layout). Re-read before editing; don't revert my changes.
- Terse and simple. Explain decisions only when they matter.
- Wiring/hardware steps: short numbered lists, one connection per line, "X → Y" with exact pins, rows and rails. No extra prose. No over-engineering, abstractions or extra dependencies.
- Don't assume parts or wiring I haven't confirmed. Check electrical safety before I connect anything to the ESP32.
- Never commit or push unless I say so. At sensible points, remind me and propose a commit message.
- After a stage: add a dated entry to docs/log.md, tick docs/roadmap.md, then suggest a commit.

## Architecture
3.5 mm Tip -> conditioning circuit -> ADC1 GPIO34 -> BPM detection -> SH1106 OLED (I2C 0x3C, SDA 21, SCL 22).
- `bpm_detector.h/.cpp`: no Arduino includes (to be reused on a Teensy 4.1). Sampling code is hardware-specific and lives elsewhere.
- Sample at ~8-11 kHz. Detect transients, estimate BPM from beat intervals, smooth, target DJ/electronic tempos. Filtering in software.

## Commands
`pio` is not on PATH; use `~/.platformio/penv/bin/pio`.
- Build: `~/.platformio/penv/bin/pio run`
- I upload and run the serial monitor myself unless I ask otherwise.
- Check live serial data: `~/.platformio/penv/bin/python tools/serial_check.py /dev/ttyUSB0` (ask me to close Teleplot/monitor first).
- From stage 4: unit-test bpm_detector on the PC with a `native` env (`pio test -e native`).
