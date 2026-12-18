# Status and handoff

Last updated 2026-12-17. Keep this current: it is how a new chat picks up.

## Where we are
- v0.1 (stages 1-5) done and tagged. Since then, all confirmed working by the user and tagged `v0.2`: RANGE and TAP buttons, new screen layout, 3.5 mm passthrough.
- Nothing half-finished. Next item not yet chosen (see Next).

### What the firmware does
- Samples GPIO34 at 8000 Hz by reading the ADC registers directly (`readAudio()` in `src/main.cpp`), median-of-3 spike filter. **Don't go back to `analogRead()` in the sampling loop**: with an unlucky code layout it fell to 7433 Hz and every BPM read 7.5% high. Check serial `rate` after firmware changes.
- Detector in `lib/bpm_detector/` (bass + mid + high onsets, capped, autocorrelation, searches down to 70 BPM and doubles). Tempo estimate 4x/s on core 0 (`snapshot()` + `process()`), screen also on core 0.
- Silence = whole-signal RMS below 25 counts (idle ~12); 2 s of it clears the history.
- Buttons (`src/buttons.cpp`): RANGE (GPIO25) cycles 80-180 (default, faster/slower patterns folded in) -> 58-115 -> 98-195. TAP (GPIO26): 4+ taps set a tapped tempo, hold 0.7 s to clear.
- Screen: top left beat dot + detected BPM (solid = locked, faint blinking = unconfirmed, `---` = nothing); top right `TAP`, tap dot, tapped tempo or `---`; waveform; bottom: range, level bar, % or CLIP.
- Serial (Teleplot): `lo hi tap range guess bpm conf level rate rms bass drawms updus gapus`.

### Measured
- Board, mid-song start: Silverio 158, Passion 121, Levels 126 locked in about 2.5 s. "Pain" reads 128.0; one section takes ~13 s.
- Bench (mid-song after silence): early guess median 1.75 s, 35% wrong; locked number 2.5 s, 15% wrong.
- Weak: Hold Your Colour (drum and bass) mostly wrong on the default range (98-195 helps); filtered intros slow (25-30 s); Sandstorm and One More Time show brief 2/3 or 4/5 readings.
- rekordbox's default 70-180 is deliberately not used: it reads Silverio as 79 instead of 158.
- Detector settings were tuned on the 10 songs they are measured on; new songs are the real test.

## Open issue: volume
- The detector needs Linux output at about 90%+, which is too loud in headphones (passthrough has no volume control).
- Suggested: an inline volume control on the headphone side (after the split). Later: an op-amp preamp for the detector only (e.g. MCP6002, to buy).
- Not yet confirmed: that VR1 is fully clockwise.

## What the user asked for
- BPM and audio waveform on the screen in real time. (done, signed off)
- Input level / volume shown, to see clipping. (done; the pot position itself can't be read, it sits in the audio path)
- Accuracy and consistency close to Pioneer/Denon hardware, from live audio. Research other detectors before tuning. (research done, below)
- A TAP button and a BPM range control (button or rotary encoder). Open to other suggestions.
- Claude may upload firmware and may play test audio from the terminal (yt-dlp / ffplay).
- Test songs: Claude picks them. The user suggested Donna Summer "I Feel Love" first.

## Next (ask the user which)
1. Drum and bass, breakbeats, filtered intros (software).
2. Detector preamp and/or headphone volume (see Open issue), probably together with RCA / 1/4" connectors. Check voltages before any pro or DJ gear. No MIDI wanted.
3. Fixed-rate sampling by hardware (ADC continuous mode) instead of a busy-wait loop.

## Test bench
- `tools/fetch_tracks.sh` downloads `tools/tracks.txt` into `test-audio/` (git-ignored). Uses yt-dlp with Node; occasional 403, rerun.
- `tools/bench/run.sh` runs all tracks. Reading by reading: `.pio/bench/bench test-audio/<name>.raw <bpm> -v`.
- On the board: `ffplay -nodisp -autoexit -ss 40 test-audio/<name>.webm` while running `tools/serial_check.py`.

## Research summary
- Pioneer DJM counters: selectable ranges above; flash when they can't count for 2 s; tap tempo fallback. Algorithm unpublished.
- Open/research trackers (BTrack, Scheirer comb filters, multi-band onset): several frequency bands, cumulative score for beat position, tempo preference to handle octave errors.
- Links: https://code.soundsoftware.ac.uk/hg/btrack/file/tip/src/BTrack.cpp , https://arxiv.org/pdf/1704.02216 , https://archives.ismir.net/ismir2006/paper/000083.pdf

## Later ideas
- Rotary encoder with push for range / menu, beat LED.
