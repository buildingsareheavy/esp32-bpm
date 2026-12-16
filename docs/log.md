# Build log

## 2026-11-17

- Toolchain and upload confirmed on Pop!_OS (user in `dialout` group).
- One SH1106 OLED works via U8g2 (SDA GPIO21, SCL GPIO22, 3V3), showing "BPM 128".
- Diode test in multimeter diode mode: 555 mV, so the diodes on hand are 1N4148.
- Decided v0.1 scope and doc structure. See [roadmap.md](roadmap.md).
- Input circuit designed on paper. See [circuit.md](circuit.md). Not built yet.

## 2026-12-16

- Moved to Claude Code. Added `CLAUDE.md`, docs, and [hardware.md](hardware.md).
- Removed the `uno` environment from `platformio.ini`.

## 2026-12-16: Stage 1 done

- B10K pot on GPIO34 (outer pins to 3V3 and GND via breadboard rails, wiper to GPIO34). Screen moved to the rails too.
- Raw reads 0-4095. `analogReadMilliVolts` reads about 142-3145 mV end to end (ADC dead zones at both ends).
- Mid-position reading matches the multimeter.
