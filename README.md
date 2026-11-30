# CH32V203 Vehicle Telemetry System

A bare-metal embedded telemetry project developed using the **WCH CH32V203 microcontroller**. The firmware measures coolant flow rate (CFR), fuel flow rate (FFR), and engine RPM using pulse-based sensors and timer input capture.

## Features

- **Coolant Flow Rate (CFR):** Measures pulse frequency and calculates flow rate and accumulated volume.
- **Fuel Flow Rate (FFR):** Measures pulse frequency and calculates flow rate and accumulated volume.
- **Engine RPM:** Calculates engine speed from the frequency of incoming pulses.
- **Timer Input Capture:** Uses TIM2 to capture incoming sensor pulses.
- **UART Telemetry:** Sends formatted measurement data over a serial connection.
- **Periodic Reporting:** Updates telemetry approximately every 100 ms.

## Hardware and Pin Configuration

| Function | CH32V203 Pin | Peripheral |
|---|---|---|
| CFR sensor | PA0 | TIM2 Channel 1 |
| FFR sensor | PA1 | TIM2 Channel 2 |
| RPM sensor | PA2 | TIM2 Channel 3 |
| UART TX | PA9 | USART1 |
| UART RX | PA10 | USART1 |

The sensor input pins are configured as inputs with pull-ups. TIM2 captures falling edges from all three sensor inputs.

## Measurement Method

The firmware uses timer input capture to measure the time between consecutive sensor pulses.

- Pulse count is used to calculate accumulated volume.
- Pulse frequency is used to calculate flow rate.
- RPM is calculated using the measured pulse frequency and pulses-per-revolution setting.

The TIM2 timer is configured for a **100 kHz tick frequency**, corresponding to a 10 µs timer resolution.

## Calibration Constants

The current source code uses the following calibration values:

| Parameter | Current value |
|---|---:|
| CFR volume per pulse | 3.590 mL |
| FFR volume per pulse | 3.590 mL |
| RPM pulses per revolution | 1 |

The flow sensor calibration values are represented internally using fixed-point arithmetic with a scaling factor of 1000.

These values should be updated if the sensors are recalibrated.

## Telemetry Output

The firmware periodically transmits:

- Engine RPM
- RPM pulse frequency
- RPM pulse count
- CFR flow rate and accumulated volume
- FFR flow rate and accumulated volume
- CFR and FFR pulse counts

Example output format:

```text
RPM: <value> (<frequency> Hz, P:<pulses>) |
CFR: <flow rate> mL/min (V:<volume> mL, P:<pulses>) |
FFR: <flow rate> mL/min (V:<volume> mL, P:<pulses>)
```

## Firmware Structure

- `main.c` — System initialization, measurement calculations and telemetry reporting.
- `speed.c` — TIM2 configuration, input capture interrupt handling, frequency measurement and pulse counting.
- `speed.h` — Function declarations and timer channel mapping.
- `clock.c / clock.h` — Clock initialization.
- `uart.c / uart.h` — UART initialization and serial communication.

## Development

The project uses the CH32V203 microcontroller and the `ch32fun` framework for low-level peripheral access.

The firmware is written in C and uses hardware timer peripherals and interrupts for pulse measurement.

## Project Purpose

This project is intended for vehicle data acquisition and monitoring. It provides real-time measurements of engine RPM, coolant flow rate and fuel flow rate through a microcontroller-based telemetry system.
