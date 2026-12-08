# ESP32 Recon Scanner

## Overview
A passive wireless survey tool built on the ESP32. It observes Wi-Fi probe
requests and Bluetooth Low Energy advertisements in the surrounding
environment, records each transmitting device once per observation window,
and reports its address and signal strength over serial.

## Requirements

- ESP32 development board
- Arduino IDE with the ESP32 core
- NimBLE-Arduino 2.x (h2zero)
- Partition scheme: *Huge APP (3MB No OTA)* recommended

## Project Structure

Each version is a self-contained Arduino sketch in its own folder. Open the
`.ino` file of the desired version; the current release is v0.6.

```
v0.1/esp32_recon_scanner_v0_1/esp32_recon_scanner_v0_1.ino
...
v0.6/esp32_recon_scanner_v0_6/esp32_recon_scanner_v0_6.ino
```

## Usage (v0.6)

Open the serial monitor at 115200 baud and issue a single-character command:

| Command | Mode |
|---------|------|
| `w` | Wi-Fi probe requests only |
| `b` | BLE advertisements only |
| `a` | Both (default) |

## Version History

### v0.1 — Network Survey
Scans nearby Wi-Fi networks and counts those operating without encryption.

### v0.2 — Visual Alert
Signals the discovery of an open network through an LED indicator.

### v0.3 — Refinement
- Strike, pause, and scan intervals defined as constants
- Clearer serial output
- Explicit Wi-Fi mode selection
- Restructured alert loop

### v0.4 — Display
Scan results presented on an OLED display.

### v0.5 — Passive Sniffing
Replaced active network scanning with passive observation of probe requests.
- OLED display and LED indicator removed
- Promiscuous-mode capture, filtered to probe request frames, logging the
  transmitter's MAC address
- Duplicate addresses suppressed for 30 seconds

**Limitations:** restricted to the 2.4 GHz band. Devices that employ MAC
address randomization appear as multiple distinct devices.

### v0.6 — Dual-Radio Observation
Probe request capture combined with BLE advertisement scanning.
- Built-in BLE stack replaced with NimBLE-Arduino 2.x, so the firmware fits
  within the ESP32's application partition
- Runtime selection between Wi-Fi only, BLE only, or both
- Independent deduplication per radio

**Limitation:** the ESP32 shares a single 2.4 GHz radio between Wi-Fi and
Bluetooth. In combined mode, each protocol receives only part of the
listening time and some packets are missed.

Developed with assistance from Claude (Anthropic).
