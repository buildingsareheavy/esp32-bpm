# Roadmap

## v0.1

Tip-only (left channel) mono input from a 3.5 mm jack, sources at line or headphone level (laptop, MacBook, iPhone, Tascam).

- [x] 1. Read a pot as a DC voltage on GPIO34 over serial
- [x] 2. Add the bias divider; idle reads about 1650 mV (raw about 1885)
- [x] 3. Add the full input circuit ([circuit.md](circuit.md)); feed in laptop or Tascam audio at low volume and view samples in the Serial Plotter
- [x] 4. Write `bpm_detector.h/.cpp` (no Arduino includes) and test it on tracks of known BPM
- [x] 5. Show the BPM on OLED 1

Current progress and next steps: [status.md](status.md).

Tag the commit `v0.1` when all five work.

## Not in v0.1

- Second OLED (input source and signal level)
- 3.5 mm passthrough (done 2026-12-17)
- DJ gear input
- Source select button
- Rotary encoder controls (BPM range, menu)
- TAP button (done 2026-12-17)
- Beat LED
- MIDI clock out
- Mic module
- LiPo battery with boost converter
- Custom PCB
- Teensy 4.1 port
- RCA/XLR

## Decisions

- Filtering is done in software. The hardware low-pass is a side effect of the 100 nF at the pin.
- Passthrough, when added, is a second jack wired in parallel with the input. No circuit change.
- Long-term tap point: a master/booth/REC out rather than a headphone out.
- Input is mono from Tip only. L/R mixing can come later.
- Second OLED, when added, goes on the ESP32's second I2C bus (no multiplexer), since all the OLEDs are fixed at 0x3C.
