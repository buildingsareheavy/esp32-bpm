#!/usr/bin/env bash
# Build the PC bench and run it on every downloaded track in tools/tracks.txt.
set -euo pipefail
cd "$(dirname "$0")/../.."
mkdir -p .pio/bench
g++ -O2 -std=c++17 -Wall -Ilib/bpm_detector tools/bench/bench.cpp lib/bpm_detector/bpm_detector.cpp -o .pio/bench/bench
grep -v '^#' tools/tracks.txt | while IFS='|' read -r name _ bpm; do
  name=$(echo "$name" | xargs); bpm=$(echo "$bpm" | xargs)
  [ -z "$name" ] && continue
  printf '%-18s ' "$name"
  if [ -f test-audio/"$name".raw ]; then
    .pio/bench/bench test-audio/"$name".raw "$bpm"
  else
    echo "(not downloaded)"
  fi
done
