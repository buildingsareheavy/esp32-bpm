# esp32-bpm

Real-time BPM detector on an ESP32. Early prototype for a larger DJ controller/mixer.

## Hardware

- Inland ESP32-WROOM-32E dev board
- Hosyond 1.3" SH1106 128x64 I2C OLED
- Breadboard and jumper wires

## Wiring

| OLED | ESP32  |
| ---- | ------ |
| GND  | GND    |
| VCC  | 3V3    |
| SCK  | GPIO22 |
| SDA  | GPIO21 |

| Button | ESP32 (other leg to GND) |
| ------ | ------ |
| RANGE  | GPIO25 |
| TAP    | GPIO26 |

Power the OLED from 3V3. ESP32 GPIO pins are not 5 V tolerant.

The analog audio input and passthrough jack are documented in [docs/circuit.md](docs/circuit.md).

## Build and upload

Requires VS Code with the PlatformIO extension.

1. Open the project folder in VS Code.
2. Select the `esp32dev` environment.
3. Upload with `pio run -t upload`, or use the PlatformIO Upload button.
4. If the upload stalls on "Connecting...", hold the BOOT button.

On Linux, add your user to the `dialout` group to access the serial port:

```
sudo usermod -aG dialout $USER
```

Then log out and back in.

## Layout

- `platformio.ini`: environments and library dependencies
- `src/main.cpp`: sampling and main loop
- `src/display.cpp`: OLED screen
- `src/buttons.cpp`: RANGE and TAP buttons
- `lib/bpm_detector/`: portable BPM detector
- `test/`: PC unit tests (`pio test -e native`)
- `tools/`: serial check, test-track download, PC bench (`tools/bench/run.sh`)

## Docs

- [Status](docs/status.md): where the project is and what's next
- [Roadmap](docs/roadmap.md): stages done and what comes later
- [Input circuit](docs/circuit.md)
- [Hardware on hand](docs/hardware.md)
- [Build log](docs/log.md)
