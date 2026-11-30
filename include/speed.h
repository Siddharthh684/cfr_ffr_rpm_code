#ifndef SPEED_H
#define SPEED_H

#include <stdint.h>

/*
 * TIM2 Input Capture Mapping (100 kHz timer tick -> 10 us/tick)
 *   PA0 -> TIM2_CH1 -> Sensor 1 (e.g., Coolant Flow - CFR)
 *   PA1 -> TIM2_CH2 -> Sensor 2 (e.g., Fuel Flow - FFR)
 * (RPM recommended on PA6 -> TIM3_CH1 to avoid PA2/PA3 USART2 conflict)
 */

void Speed_Init(void);
void Speed_Reset(void);

/* Returns frequency in millihertz (mHz = Hz * 1000), 0 when timed out */
uint32_t Speed_GetCh1_mHz(void);
uint32_t Speed_GetCh2_mHz(void);

/* Total captured pulses per channel (for volume calculations) */
uint32_t Speed_GetCh1_Pulses(void);
uint32_t Speed_GetCh2_Pulses(void);
void Speed_Reset_Pulses(void);

/* Converts millihertz (mHz) and pulses-per-rev into integer RPM */
uint32_t Speed_mHzToRPM(uint32_t freq_mhz, uint32_t pulses_per_rev);

#endif