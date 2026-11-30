#ifndef RPM_H
#define RPM_H

#include <stdint.h>

/*
 * RPM Input Capture Mapping (Non-overlapping with USART2 PA2/PA3 and TIM2 PA0/PA1)
 *   PA6 -> TIM3_CH1 (default mapping)
 *   Timer tick: 100 kHz (10 us per tick)
 */

void RPM_Init(void);
void RPM_Reset(void);

/* Returns crankshaft speed in integer RPM (0 when timed out / no recent pulses) */
uint32_t RPM_Get(void);

/* Returns measured pulse frequency in millihertz (mHz = Hz * 1000) */
uint32_t RPM_GetFreq_mHz(void);

/* Total captured pulses and reset helper */
uint32_t RPM_GetPulses(void);
void RPM_ResetPulses(void);

#endif