# EMG Assistive Coms Device

This repository contains the Arduino code for an ESP32-based assistive communication device. It functions as a Bluetooth Low Energy (BLE) mouse controlled by head/limb movements and muscle contractions.

## Features
- **BLE Mouse Emulation:** Acts as a standard Bluetooth mouse.
- **Motion Control (MPU6050):** Uses an MPU6050 accelerometer and gyroscope to control the cursor via tilt/roll.
- **Two Clicking Modes:**
  - **Dwell Mode:** Clicks automatically when the cursor is held still for a set duration.
  - **EMG Mode:** Uses an AD8232 muscle sensor to trigger clicks based on muscle contractions.
- **Mode Switching:** A physical button allows toggling between Dwell and EMG clicking modes.

## Hardware Requirements
- ESP32 Development Board
- MPU6050 Gyroscope/Accelerometer Module
- AD8232 ECG/EMG Sensor
- Push Button
- Battery & Voltage Divider (for battery monitoring)

## Dependencies
- `Adafruit MPU6050`
- `Adafruit Unified Sensor`
- `BleMouse` (ESP32 BLE Mouse library)

## Pin Configuration
- **EMG_PIN:** 36
- **MODE_BUTTON_PIN:** 27
- **BATT_PIN:** 34
- **I2C:** Default SDA/SCL pins for MPU6050

## How to Use
1. Flash the code to your ESP32.
2. Pair the device via Bluetooth (appears as "ESP32 Tilt Mouse").
3. Use movements to control the mouse cursor.
4. Press the mode button to switch between Dwell and EMG click modes.
