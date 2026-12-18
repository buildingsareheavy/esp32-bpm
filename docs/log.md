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

## 2026-12-16: Stage 2 done

- Bias divider built: R4/R5 100k from rails to node B, R3 1k to GPIO34, C2 100 nF at the pin.
- Idle reads about 1640-1710 mV, raw about 1870-1900. Raw isn't linear, so 1.65 V isn't 2048; use mV.
- Rail measures 3.28 V. Meter reads node B as 1.56 V because its ~1 MΩ input loads the 50k node.
- C2 made no visible difference at 10 readings/s. Expected to matter at full sample rate (stage 4).
- Tip: press probes onto metal (pins, wire ends, resistor legs), not into breadboard holes.

## 2026-12-17: Stage 3 done

- Full input circuit built (rows 25-45): D1/D2 at the GPIO34 row, B10K pot as VR1 (clockwise = louder), 22k R1, 10 uF C1, jack Tip/Sleeve via alligator clips.
- Linux headphone out at full volume: 1.6 Vrms on the meter (about 2.3 V peak). Safe.
- Firmware prints min/max mV per 20 ms window. Idle 1650 mV.
- 120 BPM house from YouTube, laptop max, pot fully up: about 1330-1980 mV, no clipping. Smaller than the +/-800 mV target but usable.
- `tools/serial_check.py` (rough autocorrelation of the envelope) found 120 BPM.
- Teleplot works but the default view is hard to read; reading the port with the script is easier for checks.

## 2026-12-17: Stage 4 in progress

- Added BPM detector (`lib/bpm_detector`), 14 PC tests, `native` env, and the screen (BPM, waveform, level, beat dot).
- Built with -O2. Median-of-3 filter removes ADC spikes (about +/-500 counts).
- "One More Time" read 122.9 on hardware.
- Started a real-song test bench; track download blocked (yt-dlp out of date). See [status.md](status.md).

## 2026-12-17: Stage 4, real-song testing

- Updated yt-dlp; added the PC bench (`tools/bench/`) and ran seven full tracks.
- Added mid and high band onsets; silence is now judged on the whole signal. Still D.R.E. went from no lock to 93.4.
- Fixed a false 100.8 in the "Levels" breakdown (4/5 of 126): related tempos now need ~8 s to take over.
- Board matches the bench on Levels, One More Time and Still D.R.E.; idle reads no BPM.
- Still weak: breakbeats and drum and bass.

## 2026-12-17: Stage 4, user songs and speed

- R1 changed 22k -> 4.7k (about 2x signal).
- Better onset clean-up for weaker rhythms; tempo estimate moved to core 0.
- Fixed slow first lock (about 8 s -> 2.5 s) and Silverio reading 107 instead of 158.

## 2026-12-17: Stages 4 and 5 done (v0.1)

- Added a faint, blinking early guess; history now clears after 2 s of silence.
- Found the sampling rate could drop to 7433 Hz (BPM 7.5% high) with some code layouts; the ADC is now read straight from its registers.
- User signed off v0.1.

## 2026-12-17: Buttons, screen layout, passthrough

- RANGE and TAP buttons (GPIO25/26); ranges 80-180, 58-115, 98-195.
- New screen layout.
- 3.5 mm passthrough jack wired in parallel; confirmed working.
- Added the `/handoff` command and brought all docs up to date. Tagged `v0.2`.
