# CH32V203 Vehicle Telemetry System

A bare-metal embedded telemetry project developed using the WCH CH32V203 microcontroller. The system measures Coolant Flow Rate (CFR), Fuel Flow Rate (FFR), and engine RPM using pulse-based sensors.

## Features

- Coolant flow rate measurement (CFR).
- Fuel flow rate measurement (FFR).
- Engine RPM measurement.
- Timer input capture for sensor pulse measurement.
- Interrupt-based pulse counting and frequency calculation.
- UART-based serial telemetry.
- Periodic measurement updates.

## Hardware Pin Configuration

| Function | GPIO Pin | Peripheral |
|---|---|---|
| CFR sensor | PA0 | TIM2 Channel 1 |
| FFR sensor | PA1 | TIM2 Channel 2 |
| RPM sensor | PA2 | TIM2 Channel 3 |
| UART TX | PA9 | USART1 TX |
| UART RX | PA10 | USART1 RX |

All three sensor signals are connected to the same timer peripheral, TIM2, using separate input capture channels.

## Timer Configuration

### Sensor Pulse Measurement

- Timer: TIM2
- CFR input: PA0
- FFR input: PA1
- RPM input: PA2
- Timer input capture is used to measure pulse intervals.
- Pulse counting and frequency measurement are handled through interrupts.

The timer configuration and input capture settings are implemented in the speed module.

## Measurement and Calculation

The firmware uses the incoming sensor pulses to calculate:

- **CFR:** Flow rate and accumulated coolant volume.
- **FFR:** Flow rate and accumulated fuel volume.
- **RPM:** Engine speed based on pulse frequency and pulses per revolution.

Frequency measurements are used for flow-rate and RPM calculations, while pulse counts are used to calculate accumulated volume.

## Calibration Constants

The intended calibration values are:

| Parameter | Value | Fixed-point representation |
|---|---:|---:|
| CFR volume per pulse | 2.222 mL | `2222` |
| FFR volume per pulse | 0.460 mL | `460` |
| RPM pulses per revolution | 1 | `1` |

The flow calibration values use a scaling factor of 1000.

```c
#define CFR_ML_PER_PULSE_X1000  2222ULL
#define FFR_ML_PER_PULSE_X1000  460ULL
```

Calibration values should be verified against the actual sensors.

## UART Telemetry

Serial communication is implemented using USART1.

| UART Signal | GPIO |
|---|---|
| TX | PA9 |
| RX | PA10 |

The firmware periodically transmits the measured RPM, flow rates, accumulated volumes, and pulse counts.

## Firmware Structure

- `main.c` — Application initialization, measurement calculations, and telemetry reporting.
- `speed.c` — Timer configuration, sensor input capture, frequency measurement, and pulse counting.
- `speed.h` — Speed module declarations.
- `uart.c` — USART1 initialization and serial transmission.
- `uart.h` — UART function declarations.

## Development Environment

- Microcontroller: WCH CH32V203
- Programming language: C
- Framework: ch32fun
- Build environment: PlatformIO
- Serial communication: USART1

## Project Objective

The objective is to develop a microcontroller-based vehicle telemetry system capable of monitoring engine RPM, coolant flow rate, and fuel flow rate using the CH32V203.
