# esp32_ptt
Simple ESP32-ESP32 bidirectional GPIO example.

## About
This is preliminary code to create a simple bidirectional GPIO communication between two ESP32
devices. Specifically, it is designed to allow one ESP32 to control the GPIO of another ESP32,
which could be used for a wireless PTT (Push-to-Talk) button in a ham radio setup.

> [!warning] This project is in a very preliminary state.

This code has been written almost entirely from scratch over several weeks, but remains heavily
based on the ESP-IDF examples and the content of the ESP-IDF documentation.

## Usage

> [!note] Exact instructions will come soon. The steps bellow are just reminnders for myself.

> [!todo] Automate building the _central_ and _peripheral_ versions simultaneously.

```
nix --experimental-features 'nix-command flakes' develop github:mirrexagon/nixpkgs-esp-dev#esp32c3-idf

idf.py set-target esp32c3
idf.py build
idf.py -p /dev/ttyACM0 flash monitor

```

## To DO

- [X] Simple project
- [X] GPIO read and write function
- [X] GPIO + IRQ
- [X] Clang format
- [X] BLE advertise (simple connection)
- [X] BLE advertise refactor
- [X] IDs útiles, a ser posibles 16
- [X] Service to read and write GPIO
- [X] ESP-ESP connection, crossed GPIO -> BLECENT (Ble Central)
- [X] Secure Connection
- [X] Low Power Mode
- [X] Disable all power-hungry features possible. Ask GPT
- [X] Reduce TX power, make configurable
- [ ] PTT Logic


