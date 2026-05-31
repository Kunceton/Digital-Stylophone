> **Open-source for non-commercial use only.**
> **License: [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/)**

# IMU Theremin Synthesizer (M5Stack Stick S3)

A digital Stylophone S1 instrument built on the M5Stack Stick S3 (ESP32-S3). Tilt to select notes, hold a button to play, and output BLE MIDI to GarageBand or any DAW.

## Features

- **Tilt-to-play**: Roll (X-axis) selects notes across a 12-key chromatic layout, Pitch (Y-axis) switches between natural and sharp rows
- **BLE MIDI**: Connects wirelessly to iOS GarageBand, Logic Pro, or any BLE MIDI-compatible DAW
- **Local audio**: Built-in sawtooth wave speaker feedback (auto-muted when BLE MIDI is connected)
- **Portamento**: Smooth pitch gliding when tilting during playback
- **Stylophone UI**: Metallic silver panel with 3D-shaded keys on a 240x135 LCD
- **Settings menu**: Tilt-navigated menu for BLE toggle, brightness, and volume with real-time preview
- **Persistence**: All settings saved to NVS flash, retained across reboots
- **Power management**: 30s dim → 5min standby → 15min deep sleep

## Hardware

- **Board**: M5Stack Stick S3 (ESP32-S3)
- **IMU**: BMI270 accelerometer (via M5Unified)
- **Display**: 240x135 ST7789 LCD
- **Audio**: Built-in speaker via M5Unified Speaker API

## Build & Flash

Requires [PlatformIO](https://platformio.org/).

```bash
# Install dependencies (automatic on first build)
pio run

# Build
pio run

# Flash via USB
pio run -t upload

# Monitor serial output
pio device monitor
```

## Usage

| Action | Result |
|--------|--------|
| Hold KEY2 (left button) + tilt | Play notes |
| Short press KEY1 (right button) | Switch octave (Low/Mid/High) |
| Long press KEY1 | Open Settings |
| Short press KEY1 in Settings popup | Cancel popup |
| Short press KEY2 in Settings | Confirm selection |
| Tilt in Settings | Navigate menu / adjust sliders |

## BLE MIDI Connection

1. Power on the device — it advertises as **Stylophone-S1**
2. On your phone, open GarageBand → Settings → Advanced → Bluetooth MIDI Devices
3. Select **Stylophone-S1** from the list
4. Play — sound comes from your phone, local speaker is auto-muted

## Project Structure

```
├── platformio.ini          # PlatformIO build configuration
├── docs/
│   ├── requirements.md     # Requirements specification
│   ├── design.md           # Architecture and design document
│   └── tasks.md            # Implementation plan and status
├── handoff.md              # Project handoff document
└── src/
    ├── main.cpp            # Entry point, main loop, power management
    ├── theremin_engine.*   # IMU angle tracking (roll/pitch)
    ├── theremin_voice.*    # Note mapping, portamento, MIDI dispatch
    ├── audio_feedback.*    # Local speaker sawtooth wave
    ├── midi_manager.*      # BLE MIDI (NimBLE stack)
    ├── button_handler.*    # Button input with debounce
    ├── settings.*          # Settings menu state machine
    └── ui.*                # LCD rendering (keyboard, status bar, settings)
```

## License

[![CC BY-NC-SA 4.0](https://img.shields.io/badge/License-CC%20BY--NC--SA%204.0-lightgrey.svg)](https://creativecommons.org/licenses/by-nc-sa/4.0/)

This project is licensed under the [Creative Commons Attribution-NonCommercial-ShareAlike 4.0 International License](LICENSE).

- ✅ Share — copy and redistribute the material
- ✅ Adapt — remix, transform, and build upon the material
- ❌ Commercial use is **not permitted**
- ⚠️ Must give appropriate credit and license derivatives under the same terms
