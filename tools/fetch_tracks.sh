#!/usr/bin/env bash
# Download the test tracks in tools/tracks.txt into test-audio/ (git-ignored):
#   <name>.m4a/.opus/... original audio, for playing to the ESP32
#   <name>.raw           8 kHz mono (left channel, like the Tip-only input), 16-bit, for the PC bench
set -euo pipefail
JS=$(command -v node >/dev/null && echo node || true)  # YouTube needs a JS runtime
cd "$(dirname "$0")/.."
mkdir -p test-audio
grep -v '^#' tools/tracks.txt | while IFS='|' read -r name src bpm; do
  name=$(echo "$name" | xargs); src=$(echo "$src" | xargs)
  [ -z "$name" ] && continue
  if ! ls test-audio/"$name".* >/dev/null 2>&1; then
    echo "== downloading $name"
    yt-dlp -q --no-playlist ${JS:+--js-runtimes "$JS"} -f bestaudio -o "test-audio/$name.%(ext)s" "$src" </dev/null || { echo "!! failed: $name"; continue; }
  fi
  orig=$(ls test-audio/"$name".* | grep -v '\.raw$' | head -1)
  if [ ! -f test-audio/"$name".raw ]; then
    ffmpeg -loglevel error -nostdin -i "$orig" -af "pan=mono|c0=FL" -ar 8000 -f s16le test-audio/"$name".raw
  fi
done
ls -la test-audio
