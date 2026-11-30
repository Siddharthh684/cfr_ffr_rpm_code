#include "ch32fun.h"
#include "clock.h"
#include "uart.h"
#include "speed.h"
#include "rpm.h"
#include <stdint.h>
#include <stdio.h>

/*
 * OF05ZAT Flow Sensor Calibration (Fixed-Point x1000)
 * Replace FLOW_ML_PER_PULSE_X1000 with your calibrated mL/pulse * 1000.
 *
 * Example: Suppose 1 pulse = 3.59 mL -> 3590 (mL * 1000 per pulse).
 *   Flow rate in (mL/min * 1000):
 *     Since freq_mhz is (pulses/sec * 1000):
 *     pulses/min = (freq_mhz * 60) / 1000 = (freq_mhz * 6) / 100
 *     flow_ml_per_min_x1000 = (pulses_per_min * ML_PER_PULSE_X1000)
 *   To avoid 32-bit overflow, use uint64_t intermediate math.
 */
#define CFR_ML_PER_PULSE_X1000   3590ULL
#define FFR_ML_PER_PULSE_X1000   3590ULL

/* Simple millisecond tick counter using SysTick (72 MHz -> 72,000 ticks/ms) */
static volatile uint32_t g_ms_ticks = 0;

void SysTick_Handler(void) __attribute__((interrupt));
void SysTick_Handler(void)
{
    SysTick->SR = 0;
    g_ms_ticks++;
}

static void App_SysTick_Init(void)
{
    SysTick->CTLR = 0;
    SysTick->SR   = 0;
    SysTick->CNT  = 0;
    SysTick->CMP  = (72000000U / 1000U) - 1U;
    NVIC_EnableIRQ(SysTick_IRQn);
    SysTick->CTLR = (1U << 0) | /* STE: Enable counter */
                    (1U << 1) | /* STIE: Enable interrupt */
                    (1U << 2) | /* STCLK: HCLK/1 */
                    (1U << 3);  /* STRE: Auto-reload */
}

/* Converts frequency (mHz) and pulse volume (mL * 1000 per pulse) -> (mL/min * 1000) */
static uint32_t Freq_mHz_To_Flow_mL_Per_Min_x1000(uint32_t freq_mhz, uint64_t ml_per_pulse_x1000)
{
    if (freq_mhz == 0)
    {
        return 0U;
    }

    /* (freq_mhz * 60 / 1000) * ml_per_pulse_x1000 = (freq_mhz * 6 * ml_per_pulse_x1000) / 100 */
    uint64_t scaled = ((uint64_t)freq_mhz * 6ULL * ml_per_pulse_x1000) / 100ULL;
    return (uint32_t)scaled;
}

/* Converts total pulses and (mL * 1000 per pulse) -> total volume in (mL * 1000) */
static uint32_t Pulses_To_Volume_mL_x1000(uint32_t pulses, uint64_t ml_per_pulse_x1000)
{
    uint64_t total = (uint64_t)pulses * ml_per_pulse_x1000;
    return (uint32_t)total;
}

int main(void)
{
    char tx_buf[192];
    uint32_t last_print_ms = 0;

    Clock_Init();
    uart_init();
    print_string("CH32V203 Telemetry Started (CFR=PA0, FFR=PA1, RPM=PA6, UART2=PA2/PA3)\r\n");
    App_SysTick_Init();
    Speed_Init();
    RPM_Init();

    

    while (1)
    {
        uint32_t now_ms = g_ms_ticks;

        if ((now_ms - last_print_ms) >= 100U) /* 10 Hz output */
        {
            last_print_ms = now_ms;

            uint32_t cfr_mhz = Speed_GetCh1_mHz();
            uint32_t ffr_mhz = Speed_GetCh2_mHz();

            uint32_t cfr_pulses = Speed_GetCh1_Pulses();
            uint32_t ffr_pulses = Speed_GetCh2_Pulses();

            uint32_t rpm = RPM_Get();
            uint32_t rpm_mhz = RPM_GetFreq_mHz();
            uint32_t rpm_pulses = RPM_GetPulses();

            /* Flow rates in (mL/min * 1000) */
            uint32_t cfr_mlpm_x1000 = Freq_mHz_To_Flow_mL_Per_Min_x1000(cfr_mhz, CFR_ML_PER_PULSE_X1000);
            uint32_t ffr_mlpm_x1000 = Freq_mHz_To_Flow_mL_Per_Min_x1000(ffr_mhz, FFR_ML_PER_PULSE_X1000);

            /* Total accumulated volume in (mL * 1000) */
            uint32_t cfr_vol_x1000 = Pulses_To_Volume_mL_x1000(cfr_pulses, CFR_ML_PER_PULSE_X1000);
            uint32_t ffr_vol_x1000 = Pulses_To_Volume_mL_x1000(ffr_pulses, FFR_ML_PER_PULSE_X1000);

            /* Format as integer whole + thousandths without needing %f float printf support */
            snprintf(
                tx_buf,
                sizeof(tx_buf),
                "RPM: %lu (%lu.%03lu Hz, P:%lu) | "
                "CFR: %lu.%03lu mL/min (V:%lu.%03lu mL, P:%lu) | "
                "FFR: %lu.%03lu mL/min (V:%lu.%03lu mL, P:%lu)\r\n",
                (unsigned long)rpm,
                (unsigned long)(rpm_mhz / 1000U),
                (unsigned long)(rpm_mhz % 1000U),
                (unsigned long)rpm_pulses,
                (unsigned long)(cfr_mlpm_x1000 / 1000U),
                (unsigned long)(cfr_mlpm_x1000 % 1000U),
                (unsigned long)(cfr_vol_x1000 / 1000U),
                (unsigned long)(cfr_vol_x1000 % 1000U),
                (unsigned long)cfr_pulses,
                (unsigned long)(ffr_mlpm_x1000 / 1000U),
                (unsigned long)(ffr_mlpm_x1000 % 1000U),
                (unsigned long)(ffr_vol_x1000 / 1000U),
                (unsigned long)(ffr_vol_x1000 % 1000U),
                (unsigned long)ffr_pulses
            );

            print_string(tx_buf);
        }
    }
}
