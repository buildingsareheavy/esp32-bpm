# Status and handoff

Last updated 2026-12-17. Keep this current: it is how a new chat picks up.

## Where we are
- **v0.1 done**: stages 1-5 signed off by the user on 2026-12-17, tagged `v0.1`.
- RANGE and TAP buttons wired (GPIO25/26, [circuit.md](circuit.md)); user says things look good. First version committed.
- **Latest, not committed, user to check:** RANGE cycles AUTO (80-180 with folding) -> 58-115 -> 98-195 (rekordbox presets). rekordbox's literal default 70-180 reads Silverio as 79, so AUTO is kept as default. TAP is shown in the right column next to the detected BPM; hold 0.7 s to clear.
- Display: every unconfirmed number (early guess or holding) is now faint and blinking, and stays until silence.

### What the firmware does
- Samples GPIO34 at 8000 Hz by reading the ADC registers directly (`readAudio()` in `src/main.cpp`), median-of-3 spike filter. **Don't go back to `analogRead()` in the sampling loop**: with an unlucky code layout it fell to 7433 Hz and every BPM read 7.5% high. Check serial `rate` after firmware changes.
- Detector in `lib/bpm_detector/` (bass + mid + high onsets, capped, autocorrelation, searches down to 70 BPM and doubles). Tempo estimate 4x/s on core 0 (`snapshot()` + `process()`), screen also on core 0.
- Silence = whole-signal RMS below 25 counts (idle ~12); 2 s of it clears the history.
- Screen: BPM solid = locked, blinking = holding, faint blinking = unconfirmed early guess, `---` = nothing. Beat dot, waveform, input level % / CLIP.
- Serial (Teleplot): `lo hi guess bpm conf level rate rms bass drawms updus gapus`.

### Measured
- Board, mid-song start: Silverio 158, Passion 121, Levels 126 locked in about 2.5 s. "Pain" reads 128.0; one section takes ~13 s.
- Bench (mid-song after silence): early guess median 1.75 s, 35% wrong; locked number 2.5 s, 15% wrong.
- Weak: Hold Your Colour (drum and bass) mostly wrong; filtered intros slow (25-30 s); Sandstorm and One More Time show brief 2/3 or 4/5 readings.
- R1 is 4.7k (see [circuit.md](circuit.md)).

## What the user asked for
- BPM and audio waveform on the screen in real time. (done, signed off)
- Input level / volume shown, to see clipping. (done; the pot position itself can't be read, it sits in the audio path)
- Accuracy and consistency close to Pioneer/Denon hardware, from live audio. Research other detectors before tuning. (research done, below)
- A TAP button and a BPM range control (button or rotary encoder). Open to other suggestions.
- Claude may upload firmware and may play test audio from the terminal (yt-dlp / ffplay).
- Test songs: Claude picks them. The user suggested Donna Summer "I Feel Love" first.

## Next
- Done 2026-12-17: screen layout changes and 3.5 mm passthrough, both confirmed working by the user.
- Open: user needs Linux at 90%+ for the detector, which is too loud in headphones. Suggested an inline volume control on the headphone side; a detector preamp later.
1. Audio passthrough (user's pick after the buttons): second 3.5 mm jack in parallel first; RCA / 1/4" later. No MIDI wanted.
2. Drum and bass, breakbeats, filtered intros.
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
