# Status and handoff

Last updated 2026-12-17. Keep this current: it is how a new chat picks up.

## Where we are
- Stages 1-3 done and committed.
- Stage 4 (BPM detector) **in progress**: code written, 14 PC tests pass, firmware builds and is uploaded to the ESP32.
- Stage 5 (BPM on screen): screen code already written and running; not signed off.

### What the firmware does now
- Samples GPIO34 at 8000 Hz (median-of-3 spike filter). Detector in `lib/bpm_detector/`, screen in `src/display.cpp` (its own task on core 0).
- Screen: BPM (`---` = no lock, blinking = holding last value), beat dot, 2.5 s waveform, input level bar with % / CLIP.
- Serial: Teleplot-format lines (`lo hi bpm conf level rate rms bass drawms updus`).

### Measured on hardware
- Daft Punk "One More Time": settles at 122.9 (listed ~123), range 121.6-123.2. Rate exactly 8000.
- Idle after fixes: no false BPM, IN about 4%. Music: IN 9-22% (signal is low even at full laptop volume, still works).
- Screen about 20 fps. Tempo estimate takes about 3.4 ms.

### Not yet verified
- Beat dot (predicted from tempo): confirmed by user, flashes on the beat.
- Some earlier "idle" readings were polluted by leftover `speaker-test` tones (now stopped). Ctrl+C stops it.
- Only one known-BPM track tested.

## What the user asked for
- BPM and audio waveform on the screen in real time. (done, needs sign-off)
- Input level / volume shown, to see clipping. (done; the pot position itself can't be read, it sits in the audio path)
- Accuracy and consistency close to Pioneer/Denon hardware, from live audio. Research other detectors before tuning. (research done, below)
- A TAP button and a BPM range control (button or rotary encoder). Open to other suggestions.
- Claude may upload firmware and may play test audio from the terminal (yt-dlp / ffplay).
- Test songs: Claude picks them. The user suggested Donna Summer "I Feel Love" first.

## Next steps, in order
1. **PC test bench with real songs** (agreed, started).
   - Done: `tools/tracks.txt`, `tools/fetch_tracks.sh`, `test-audio/` (git-ignored). Downloads go to files so the PC and ESP32 get identical audio.
   - **Blocked:** yt-dlp 2025.12.08 got HTTP 403. Proposed `yt-dlp -U`; **user has not answered**. If still failing it may need a JS runtime (ask before installing). fetch_tracks.sh has not completed a run.
   - Done: `tools/bench/` (`bench.cpp`, `run.sh`). `tools/bench/run.sh` runs all downloaded tracks; checked on a synthetic 128 BPM click (reads 128.0). One track with per-0.5 s output: `.pio/bench/bench test-audio/<name>.raw <bpm> -v`.
   - Listed BPMs in tracks.txt are from memory: verify them.
   - Then play tracks with `ffplay -nodisp -autoexit` and compare with `tools/serial_check.py`.
2. Beat dot: checked, OK.
3. Pioneer-style ranges: 70-139 / 91-180 / 70-180 (currently fixed 80-180). Fixes half/double errors.
4. Steadier readout: change the number only when the new value holds.
5. Multi-band onset detection (kick + mid + high) for tracks without a steady kick.
6. Better beat tracking (BTrack-style) if the dot is still off.
7. Sign off stages 4 and 5, tick roadmap, tag `v0.1`.

## Research summary
- Pioneer DJM counters: selectable ranges above; flash when they can't count for 2 s; tap tempo fallback. Algorithm unpublished.
- Open/research trackers (BTrack, Scheirer comb filters, multi-band onset): several frequency bands, cumulative score for beat position, tempo preference to handle octave errors.
- Links: https://code.soundsoftware.ac.uk/hg/btrack/file/tip/src/BTrack.cpp , https://arxiv.org/pdf/1704.02216 , https://archives.ismir.net/ismir2006/paper/000083.pdf

## Ideas for after v0.1
- TAP button (long press: freeze, or x2 / /2).
- Rotary encoder with push: choose BPM range; later a menu (brightness, sensitivity).
- Beat LED.
- MIDI clock out (USB or DIN).
