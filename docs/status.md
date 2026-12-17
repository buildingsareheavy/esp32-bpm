# Status and handoff

Last updated 2026-12-17. Keep this current: it is how a new chat picks up.

## Where we are
- Stages 1-3 done and committed.
- Stage 4 (BPM detector): multi-band version committed, 16 PC tests pass, uploaded to the ESP32. **Waiting for user sign-off.**
- Stage 5 (BPM on screen): screen code running; not signed off.

### What the firmware does now
- Samples GPIO34 at 8000 Hz (median-of-3 spike filter). Detector in `lib/bpm_detector/` (bass + mid + high onsets), screen in `src/display.cpp`; screen and tempo estimate each have a task on core 0.
- Silence = whole-signal RMS below 25 counts (idle is ~13). Beat dot uses bass onsets only.
- A tempo at a simple ratio (4/5, 2/3, 1/2...) of an established lock needs ~8 s to replace it.
- Screen: BPM (`---` = no lock, blinking = holding last value), beat dot, 2.5 s waveform, input level bar with % / CLIP.
- Serial: Teleplot-format lines (`lo hi bpm conf level rate rms bass drawms updus gapus`).

### Measured (bench on full tracks; board spot checks)
| Track | Listed (from memory) | Reads | Time locked |
|---|---|---|---|
| I Feel Love | ? | 126.7 | 92% |
| One More Time | 123 | 122.9 (board too) | 52% (filtered intro, long breakdown) |
| Levels | 126 | 126.0 (board too) | 72% |
| Sandstorm | 136 | 136.1 | 67% |
| Still D.R.E. | 93 | 93.4 (board too) | 60% |
| Firestarter | 141 | 141.5 | 1% (breakbeat) |
| Hold Your Colour | 174 | 87 / 116 / 174 | 69% locked, mostly wrong |

- Tempo estimate takes about 7 ms. Screen about 20 fps.
- Beat dot confirmed by user (before the multi-band change).

## What the user asked for
- BPM and audio waveform on the screen in real time. (done, needs sign-off)
- Input level / volume shown, to see clipping. (done; the pot position itself can't be read, it sits in the audio path)
- Accuracy and consistency close to Pioneer/Denon hardware, from live audio. Research other detectors before tuning. (research done, below)
- A TAP button and a BPM range control (button or rotary encoder). Open to other suggestions.
- Claude may upload firmware and may play test audio from the terminal (yt-dlp / ffplay).
- Test songs: Claude picks them. The user suggested Donna Summer "I Feel Love" first.

## Latest round (2026-12-17)
- User swapped R1 22k -> 4.7k: signal about 2x (IN 15-30% with music, 4-12% idle).
- Detector now keeps only onsets above their local average, smooths them (+-10 ms), has a half/double tie-break, and remembers an established tempo across `---` gaps (forgotten on silence).
- Bench time locked: Silverio 6 -> 56% (reads 107, **user should verify by tapping**), Flirts 93% (120.5), Pain 20 -> 50% (128, matches Beatport), Still D.R.E. 86%, Levels 84%, Firestarter 1 -> 51%.
- Board: all three user songs get a reading. Silverio's first one came about 24 s into the clip; Pain dropped out again after ~10 s.
- Regressions/limits: Sandstorm shows 91/109 for part of one section; Silverio shows 158 for ~9 s; Hold Your Colour still mostly wrong.
- Tempo estimate (~7 ms) now runs in its own task on core 0 from a snapshot (`snapshot()` + `process()`). Longest sampling gap 7.5 -> 1.2 ms (serial `gapus`). **Not committed yet; user to check.**
- Settings were tuned on the same 10 songs they are measured on; test new ones.
- Screen: IN number now shows the peak of the last second.

## Speed and Silverio round (2026-12-17, **not committed yet**)
- User: screen good; Silverio is 158 (read 107); slow to sync (compared with realtime-bpm-analyzer.com).
- Slow sync cause: the jump from silence to music made one huge onset that swamped the history for 8 s. Onsets are now capped (0.7). Also: first estimate after 2 s, 4 estimates/s, confidence corrected for short history.
- 158: its strongest repeat is 79 BPM, just under the range. Now searches down to 70 and doubles.
- Board, mid-song start: Silverio, Passion, Pain, Levels all show a reading in about 2.5 s. Bench: Silverio 158 for 100% of readings. 18 PC tests pass.
- First value can be off by 1-2 BPM and settles. Filtered intros (Still D.R.E., One More Time) still take 25-30 s from the start of the file.

## Next steps, in order
1. User checks on hardware: BPM with their own music, beat dot, screen. Then sign off stages 4 and 5, tick roadmap, tag `v0.1`.
2. BPM range select (70-139 / 91-180 / 70-180) with a button or encoder. Needs wiring. Bench: 91-180 helps Hold Your Colour (46% correct vs 21%), 70-139 suits slower music. `BpmDetector` already takes min/max.
3. TAP button.
4. Weak spots: breakbeats (Firestarter), drum and bass (Hold Your Colour), slow first lock on filtered intros.
5. Verify the listed BPMs in `tools/tracks.txt`.

Steadier readout: not needed so far (locked readings vary by about 0.1-0.3).

## Test bench
- `tools/fetch_tracks.sh` downloads `tools/tracks.txt` into `test-audio/` (git-ignored). Uses yt-dlp with Node; occasional 403, rerun.
- `tools/bench/run.sh` runs all tracks. Per 0.5 s: `.pio/bench/bench test-audio/<name>.raw <bpm> -v`.
- On the board: `ffplay -nodisp -autoexit -ss 40 test-audio/<name>.webm` while running `tools/serial_check.py`.

## Research summary
- Pioneer DJM counters: selectable ranges above; flash when they can't count for 2 s; tap tempo fallback. Algorithm unpublished.
- Open/research trackers (BTrack, Scheirer comb filters, multi-band onset): several frequency bands, cumulative score for beat position, tempo preference to handle octave errors.
- Links: https://code.soundsoftware.ac.uk/hg/btrack/file/tip/src/BTrack.cpp , https://arxiv.org/pdf/1704.02216 , https://archives.ismir.net/ismir2006/paper/000083.pdf

## Ideas for after v0.1
- TAP button (long press: freeze, or x2 / /2).
- Rotary encoder with push: choose BPM range; later a menu (brightness, sensitivity).
- Beat LED.
- MIDI clock out (USB or DIN).
