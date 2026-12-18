# Input circuit

3.5 mm jack -> conditioning -> ESP32 ADC1 (GPIO34).

## Why each part exists

- **ADC:** reads 0-3.3 V as 0-4095. It can't read negative voltage.
- **Bias (R4, R5):** splits 3.3 V in half so silence rests at 1.65 V (about 2048). Audio wiggles around that.
- **C1:** passes the wiggle, blocks the source's DC.
- **VR1:** volume knob. Keeps the signal inside the ADC window.
- **R1:** fixed series resistor so the worst-case source can't overdrive the pin even with VR1 fully up.
- **R3, D1, D2:** backup protection. D1 and D2 shunt excess voltage to the 3.3 V or GND rail. R3 limits the current.
- **C2:** smooths noise and helps the ADC sample cleanly.

## Connections

1. Tip -> R1 -> VR1 pin 1
2. VR1 pin 3 -> GND
3. VR1 wiper (pin 2) -> C1 negative (striped side)
4. C1 positive -> node B
5. R4: 3V3 -> node B. R5: node B -> GND
6. Node B -> R3 -> GPIO34
7. At GPIO34: C2 -> GND
8. D1: anode at GPIO34, cathode (banded end) at 3V3
9. D2: anode at GND, cathode (banded end) at GPIO34
10. Sleeve -> GND
11. Ring: not connected to the detector; it only passes through (see Passthrough)

Node A = junction of R1 and VR1 pin 1. Node B = junction of C1, R4, R5 and R3.

R2 is skipped on purpose: it was the Ring mixing resistor, dropped for v0.1.

## As built on the breadboard

Screen and power use rows 1-24. Rails: red = 3V3, blue = GND. All parts on one side of the center gap.

| Where | What is in it |
| --- | --- |
| row 25 (node B) | R4 from red rail, R5 to blue rail, R3 to row 30, wire from row 45 |
| row 30 | R3, C2 to blue rail, D1 to red rail (band at rail), D2 to blue rail (band at row 30), wire to GPIO34 |
| row 35 | R1 4.7k (to row 42), jack Tip (alligator clip + jumper) |
| rows 40 / 41 / 42 | VR1 left / middle / right pin |
| row 40 | wire to blue rail |
| row 41 | C1 striped (-) leg; C1 + leg in row 45 |
| row 45 | wire to row 25 |
| blue rail | jack Sleeve |

Clockwise on VR1 = louder.

Also on the board: RANGE button rows 50-52, TAP button rows 56-58, passthrough Ring tie in row 47 (sections below).

## Buttons (after v0.1)

4-leg tactile buttons across the center gap; use two diagonal legs. No resistors: the ESP32's internal pull-ups are used.

| Button | Signal leg | Other (diagonal) leg |
| --- | --- | --- |
| RANGE | row 50 -> GPIO25 | row 52 -> blue rail |
| TAP | row 56 -> GPIO26 | row 58 -> blue rail |

## Passthrough (output jack)

A second 3.5 mm jack in parallel with the input, so audio goes straight through. No parts and no code.

| Output jack lug | Goes to |
| --- | --- |
| Tip | row 35 (same row as input Tip and R1) |
| Ring | row 47, together with the input jack's Ring lug |
| Sleeve | blue rail |

## Parts

| Ref | Value | Notes |
| --- | ----- | ----- |
| R1 | 4.7k | |
| VR1 | 10k linear pot | confirm the value printed on the pot |
| C1 | 10 uF electrolytic | + at node B |
| R4, R5 | 100k each | |
| R3 | 1k | |
| C2 | 100 nF ceramic | |
| D1, D2 | 1N4148 | tested at 555 mV in diode mode |

## Voltage math

Worst case assumed: 5 V peak (3.5 Vrms) from a DJ headphone out. Verify with the multimeter before connecting real gear.

- **Bias:** 3.3 x 100k / 200k = 1.65 V.
- **Laptop at full volume (2.3 V peak), VR1 fully up:** about 1.5 V peak at B, so 0.15-3.15 V at the pin. No clamping.
- **Worst case (5 V peak), VR1 fully up:** about 3.2 V peak at B, which the diodes clamp. **Turn VR1 down before connecting DJ gear or anything louder than a laptop.**
- **Quiet source, VR1 fully up:** 0.2 V peak gives about 0.13 V at B, roughly 160 ADC counts. Turn the source up if needed.
- **ADC usable range:** about 0.15-2.45 V at 11 dB attenuation. Aim for roughly +/-0.8 V around 1.65 V.
- **High-pass corner:** 1 / (2 pi x 50k x 10 uF) = 0.3 Hz. Bias settles in about 2 s after power-up (time constant 0.5 s).
- **Low-pass corner:** set by C2 charging through R3 plus the source impedance at B. About 1.6 kHz with VR1 at minimum, about 380 Hz with VR1 fully up (R3 + 4.7k||10k = 4.2k). Fine for kick detection.
- **Load on the source:** R1 + VR1 = 14.7k. Trivial for a headphone amp.
- **Diodes:** 1N4148 clamps about 0.5 V past the rails, so the pin could reach about 3.8 V in a fault. They are a backup only. BAT43 would clamp tighter.

## Before connecting anything

1. Measure the source: multimeter on AC volts, Tip to Sleeve, max volume, a low test tone (60-100 Hz; cheap meters read low at higher frequencies), nothing else connected. Multiply the reading by 1.41 to get peak volts. If it's above 5 V peak, redo the math.
2. Build on the breadboard with R3 not connected to GPIO34.
3. Turn VR1 fully down (wiper at GND).
4. Power only 3V3 and GND from the ESP32. Check these with the multimeter:
   - DC at node B: 1.65 V.
   - DC at the GPIO34 side of R3: 1.65 V.
5. Connect GPIO34. Play the source at low volume and raise VR1 slowly.
