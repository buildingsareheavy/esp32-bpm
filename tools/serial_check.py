# Record the ESP32's Teleplot-style serial lines (">name:value") and summarize them.
# Usage: ~/.platformio/penv/bin/python tools/serial_check.py /dev/ttyUSB0 [seconds]
# Close Teleplot / the serial monitor first (one program per port).
import sys
import time

import serial

port = sys.argv[1]
seconds = float(sys.argv[2]) if len(sys.argv) > 2 else 10

s = serial.Serial()
s.port, s.baudrate, s.timeout = port, 115200, 1
s.dtr = s.rts = False  # don't reset the board
s.open()
data = {}
end = time.time() + seconds
while time.time() < end:
    line = s.readline().decode(errors="ignore").strip()
    if line.startswith(">") and ":" in line:
        key, _, val = line[1:].partition(":")
        try:
            data.setdefault(key, []).append(float(val))
        except ValueError:
            pass
s.close()

for key, vals in data.items():
    v = sorted(vals)
    print(f"{key:6} n={len(v):4}  min {v[0]:8.2f}  median {v[len(v) // 2]:8.2f}  max {v[-1]:8.2f}  last {vals[-1]:8.2f}")
if "bpm" in data:
    print("bpm over time:", " ".join(f"{b:.1f}" for b in data["bpm"]))
