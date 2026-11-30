# CH32V203 Vehicle Telemetry System

## Overview

This project uses the **CH32V203 microcontroller** to measure and monitor three vehicle parameters:

- **RPM:** Engine rotational speed.
- **CFR:** Coolant flow rate.
- **FFR:** Fuel flow rate.

The microcontroller measures incoming sensor pulses using timer input capture and calculates the corresponding values. Telemetry data is transmitted through UART.

## Hardware

- CH32V203C6T6 microcontroller
- RPM sensor input
- Coolant flow rate (CFR) sensor input
- Fuel flow rate (FFR) sensor input
- USB-to-UART adapter for serial monitoring

## Pin Configuration

| Function | GPIO Pin | Peripheral |
|---|---|---|
| CFR | PA0 | TIM2_CH1 |
| FFR | PA1 | TIM2_CH2 |
| RPM | PA6 | TIM3_CH1 |
| UART TX | PA2 | USART2_TX |
| UART RX | PA3 | USART2_RX |

## Working Principle

### 1. RPM Measurement
- Uses TIM3 input capture on PA6.
- Measures the time between consecutive falling edges.
- Calculates pulse frequency and converts it into RPM.
- Currently configured for 1 pulse per revolution.

### 2. Coolant Flow Rate (CFR)
- Uses TIM2 input capture on PA0.
- Measures incoming sensor pulse frequency.
- Calculates flow rate and accumulated volume using a pulse-volume calibration constant.

### 3. Fuel Flow Rate (FFR)
- Uses TIM2 input capture on PA1.
- Measures incoming sensor pulse frequency.
- Calculates flow rate and accumulated volume using a pulse-volume calibration constant.

### 4. UART Communication
- Uses USART2.
- Transmits RPM, CFR, FFR, pulse frequency, pulse count and accumulated volume.
- Outputs telemetry periodically.

## Software

- C programming language
- PlatformIO
- VS Code
- ch32fun framework

## Project Structure

- `main.c` – Main application and telemetry calculations.
- `rpm.c / rpm.h` – RPM measurement module.
- `speed.c / speed.h` – CFR and FFR pulse measurement module.
- `uart.c / uart.h` – UART communication module.
- `clock.c / clock.h` – Clock configuration.

## Current Calibration Settings

The current `main.c` defines:

- CFR: 3.590 mL/pulse
- FFR: 3.590 mL/pulse

These are the values currently configured in the source code and should be verified against the actual sensor calibration before using the reported flow rates as accurate measurements.

RPM is currently configured for 1 pulse per revolution.

## Status

Firmware development and pulse measurement implementation are in progress. Sensor calibration and hardware validation are required for accurate vehicle measurements.
