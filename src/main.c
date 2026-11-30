
#include "ch32fun.h"
#include "clock.h"
#include "uart.h"
#include "speed.h"

#include <stdint.h>
#include <stdio.h>

/* Flow sensor calibration (mL per pulse x 1000) */
#define CFR_ML_PER_PULSE_X1000   2222ULL
#define FFR_ML_PER_PULSE_X1000   460ULL

/* RPM calibration */
#define RPM_PULSES_PER_REV       1UL

/* Filter configuration */
#define MEDIAN_WINDOW_SIZE       5U

/* EMA alpha = 0.4 = 2/5 */
#define EMA_ALPHA_NUMERATOR      2UL
#define EMA_ALPHA_DENOMINATOR    5UL

/* Millisecond counter */
static volatile uint32_t g_ms_ticks = 0;


/* =====================================================
   SYSTICK
   ===================================================== */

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

    SysTick->CMP = (72000000U / 1000U) - 1U;

    NVIC_EnableIRQ(SysTick_IRQn);

    SysTick->CTLR = (1U << 0) |
                    (1U << 1) |
                    (1U << 2) |
                    (1U << 3);
}


/* =====================================================
   MOVING MEDIAN FILTER
   ===================================================== */

typedef struct
{
    uint32_t samples[MEDIAN_WINDOW_SIZE];
    uint8_t index;
    uint8_t count;

} MedianFilter;


static uint32_t MedianFilter_Update(
    MedianFilter *filter,
    uint32_t new_sample)
{
    uint32_t sorted[MEDIAN_WINDOW_SIZE];

    /* Insert new sample into circular buffer */
    filter->samples[filter->index] = new_sample;

    filter->index++;

    if (filter->index >= MEDIAN_WINDOW_SIZE)
    {
        filter->index = 0;
    }

    if (filter->count < MEDIAN_WINDOW_SIZE)
    {
        filter->count++;
    }

    /* Copy valid samples */
    for (uint8_t i = 0; i < filter->count; i++)
    {
        sorted[i] = filter->samples[i];
    }

    /* Insertion sort */
    for (uint8_t i = 1; i < filter->count; i++)
    {
        uint32_t key = sorted[i];
        int j = (int)i - 1;

        while (j >= 0 && sorted[j] > key)
        {
            sorted[j + 1] = sorted[j];
            j--;
        }

        sorted[j + 1] = key;
    }

    /* Find median */
    if (filter->count % 2U == 1U)
    {
        return sorted[filter->count / 2U];
    }
    else
    {
        uint64_t middle_sum =
            (uint64_t)sorted[filter->count / 2U] +
            sorted[(filter->count / 2U) - 1U];

        return (uint32_t)(middle_sum / 2ULL);
    }
}


/* =====================================================
   FIRST ORDER EMA FILTER
   ===================================================== */

typedef struct
{
    uint32_t previous_output;
    uint8_t initialized;

} EMAFilter;


static uint32_t EMAFilter_Update(
    EMAFilter *filter,
    uint32_t new_sample)
{
    /* Initialize using first input */
    if (!filter->initialized)
    {
        filter->previous_output = new_sample;
        filter->initialized = 1;

        return new_sample;
    }

    /*
       EMA equation:

       Output = 0.4 * Input + 0.6 * Previous Output

       Integer implementation:

       Output = (2 * Input + 3 * Previous Output) / 5
    */

    /* If signal has stopped, clear the EMA output */
    if (new_sample == 0U)
    {
        filter->previous_output = 0U;
        return 0U;
    }

    uint64_t result =
        (uint64_t)EMA_ALPHA_NUMERATOR * new_sample +
        (uint64_t)(EMA_ALPHA_DENOMINATOR -
                   EMA_ALPHA_NUMERATOR) *
                   filter->previous_output;

    result += EMA_ALPHA_DENOMINATOR / 2U;

    result /= EMA_ALPHA_DENOMINATOR;

    filter->previous_output = (uint32_t)result;

    return filter->previous_output;
}


/* =====================================================
   FLOW CALCULATIONS
   ===================================================== */

static uint32_t Freq_mHz_To_Flow_mL_Per_Min_x1000(
    uint32_t freq_mhz,
    uint64_t ml_per_pulse_x1000)
{
    if (freq_mhz == 0U)
    {
        return 0U;
    }

    uint64_t scaled =
        ((uint64_t)freq_mhz * 6ULL *
         ml_per_pulse_x1000) / 100ULL;

    return (uint32_t)scaled;
}


static uint32_t Pulses_To_Volume_mL_x1000(
    uint32_t pulses,
    uint64_t ml_per_pulse_x1000)
{
    uint64_t total =
        (uint64_t)pulses * ml_per_pulse_x1000;

    return (uint32_t)total;
}


/* =====================================================
   MAIN
   ===================================================== */

int main(void)
{
    char tx_buf[192];

    uint32_t last_print_ms = 0;

    /* Three moving median filters */
    MedianFilter cfr_median = {0};
    MedianFilter ffr_median = {0};
    MedianFilter rpm_median = {0};

    /* Three EMA filters */
    EMAFilter cfr_ema = {0};
    EMAFilter ffr_ema = {0};
    EMAFilter rpm_ema = {0};


    Clock_Init();

    uart_init();

    print_string(
        "CH32V203 Telemetry Started "
        "(CFR=PA0, FFR=PA1, RPM=PA2, UART1=PA9/PA10)\r\n"
    );

    App_SysTick_Init();

    Speed_Init();


    while (1)
    {
        uint32_t now_ms = g_ms_ticks;

        /* 100 ms sampling interval = 10 Hz */
        if ((now_ms - last_print_ms) >= 100U)
        {
            last_print_ms = now_ms;


            /* -----------------------------------------
               1. READ RAW FREQUENCIES
               ----------------------------------------- */

            uint32_t cfr_raw = Speed_GetCh1_mHz();
            uint32_t ffr_raw = Speed_GetCh2_mHz();
            uint32_t rpm_raw = Speed_GetCh3_mHz();


            /* -----------------------------------------
               2. APPLY MOVING MEDIAN FILTER
               ----------------------------------------- */

            uint32_t cfr_median_out =
                MedianFilter_Update(&cfr_median, cfr_raw);

            uint32_t ffr_median_out =
                MedianFilter_Update(&ffr_median, ffr_raw);

            uint32_t rpm_median_out =
                MedianFilter_Update(&rpm_median, rpm_raw);


            /* -----------------------------------------
               3. APPLY EMA FILTER
               ----------------------------------------- */

            uint32_t cfr_mhz =
                EMAFilter_Update(&cfr_ema, cfr_median_out);

            uint32_t ffr_mhz =
                EMAFilter_Update(&ffr_ema, ffr_median_out);

            uint32_t rpm_mhz =
                EMAFilter_Update(&rpm_ema, rpm_median_out);


            /* -----------------------------------------
               4. READ PULSE COUNTS
               ----------------------------------------- */

            uint32_t cfr_pulses = Speed_GetCh1_Pulses();
            uint32_t ffr_pulses = Speed_GetCh2_Pulses();
            uint32_t rpm_pulses = Speed_GetCh3_Pulses();


            /* -----------------------------------------
               5. CALCULATE RPM
               ----------------------------------------- */

            uint32_t rpm =
                Speed_mHzToRPM(rpm_mhz, RPM_PULSES_PER_REV);


            /* -----------------------------------------
               6. CALCULATE FLOW RATES
               ----------------------------------------- */

            uint32_t cfr_mlpm_x1000 =
                Freq_mHz_To_Flow_mL_Per_Min_x1000(
                    cfr_mhz,
                    CFR_ML_PER_PULSE_X1000
                );

            uint32_t ffr_mlpm_x1000 =
                Freq_mHz_To_Flow_mL_Per_Min_x1000(
                    ffr_mhz,
                    FFR_ML_PER_PULSE_X1000
                );


            /* -----------------------------------------
               7. CALCULATE TOTAL VOLUME
               ----------------------------------------- */

            uint32_t cfr_vol_x1000 =
                Pulses_To_Volume_mL_x1000(
                    cfr_pulses,
                    CFR_ML_PER_PULSE_X1000
                );

            uint32_t ffr_vol_x1000 =
                Pulses_To_Volume_mL_x1000(
                    ffr_pulses,
                    FFR_ML_PER_PULSE_X1000
                );


            /* -----------------------------------------
               8. UART OUTPUT
               ----------------------------------------- */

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


