# Record 10 s of ">min:/>max:" serial lines from the ESP32 and summarize level, clipping and a rough BPM.
# Usage: ~/.platformio/penv/bin/python tools/serial_check.py /dev/ttyUSB0   (close Teleplot / serial monitor first)
import serial, time, sys
port = sys.argv[1]
s = serial.Serial()
s.port = port; s.baudrate = 115200; s.timeout = 1
s.dtr = False; s.rts = False
s.open()
end = time.time() + 10
lo, hi = [], []
while time.time() < end:
    line = s.readline().decode(errors="ignore").strip()
    if line.startswith(">min:"): lo.append(int(line[5:]))
    elif line.startswith(">max:"): hi.append(int(line[5:]))
s.close()
n = min(len(lo), len(hi)); lo, hi = lo[:n], hi[:n]
print("windows:", n)
if n:
    sl, sh = sorted(lo), sorted(hi)
    p = lambda a, q: a[int(q * (len(a) - 1))]
    print("min line: lowest %d, 5%% %d, median %d" % (sl[0], p(sl, .05), p(sl, .5)))
    print("max line: median %d, 95%% %d, highest %d" % (p(sh, .5), p(sh, .95), sh[-1]))
    print("flat at floor (<=150mV):", sum(v <= 150 for v in lo), " at ceiling (>=3100):", sum(v >= 3100 for v in hi))
    env = [h - l for h, l in zip(hi, lo)]
    m = sum(env) / n; e = [x - m for x in env]
    best = max(range(16, 38), key=lambda k: sum(e[i] * e[i + k] for i in range(n - k)))  # 0.32-0.74 s lags
    print("swing median %d mV; strongest repeat every %d ms -> %.0f BPM" % (sorted(env)[n // 2], best * 20, 60000 / (best * 20)))
