#include "rpm.h"
#include "ch32fun.h"
#include <stdint.h>
#include "funconfig.h"
/*
 * Verify against your actual RPM pickup signal:
 *   - 1UL for 1 pulse per crankshaft revolution
 *   - Number of teeth if reading a multi-tooth crank trigger wheel
 *   - Note: an ignition-coil tap on a 4-stroke single often produces 0.5 pulses/rev
 *     (1 pulse every 2 revolutions), which would require scaling accordingly.
 */
#define RPM_PULSES_PER_REV        1UL

/* Set to 1 for open-collector/open-drain signals needing an internal pull-up to VDD,
 * or 0 for active push-pull signals (or signals with external pull-up/conditioning). */
#define RPM_USE_INTERNAL_PULLUP   1

/* Target 100 kHz timer tick (10 us per tick) -> 100,000,000 mHz*ticks per second */
#define RPM_TICK_HZ               100000UL
#define RPM_MHZ_SCALE             100000000UL
#define RPM_TIMER_MAX_COUNT       65536UL

/* Number of 16-bit timer overflows (~655 ms each at 100 kHz) before RPM drops to 0 */
#define RPM_TIMEOUT_OVERFLOWS     2UL

static volatile uint32_t rpm_prev_capture = 0;
static volatile uint32_t rpm_overflows = 0;
static volatile uint32_t rpm_freq_mhz = 0;
static volatile uint32_t rpm_value = 0;
static volatile uint32_t rpm_pulses = 0;
static volatile uint8_t  rpm_first_edge = 1;

/* Computes TIM3 input clock (CK_PSC) from SYSCLK/HCLK and RCC_CFGR0 PPRE1[2:0] */
static uint32_t RPM_GetTimerClock_Hz(void)
{
    uint32_t hclk = FUNCONF_SYSTEM_CORE_CLOCK;
    uint32_t ppre1 = (RCC->CFGR0 >> 8) & 0x7U;
    uint32_t div = 1U;

    if (ppre1 >= 4U)
    {
        /* 100: /2, 101: /4, 110: /8, 111: /16 */
        div = 1U << (ppre1 - 3U);
    }

    uint32_t pclk1 = hclk / div;

    /* General-purpose timer clock is PCLK1 when PPRE1 == 1, else 2 * PCLK1 */
    return (div == 1U) ? pclk1 : (pclk1 * 2U);
}

static uint32_t RPM_Compute_Ticks(uint32_t curr, uint32_t prev, uint32_t overflows)
{
    if (curr >= prev)
    {
        return (overflows * RPM_TIMER_MAX_COUNT) + (curr - prev);
    }
    else
    {
        if (overflows == 0)
        {
            return 0;
        }
        return ((overflows - 1UL) * RPM_TIMER_MAX_COUNT) +
               (RPM_TIMER_MAX_COUNT - prev) + curr;
    }
}

void TIM3_IRQHandler(void) __attribute__((interrupt));
void TIM3_IRQHandler(void)
{
    uint16_t status = TIM3->INTFR;
    uint16_t clear_mask = 0xFFFFU;
    uint8_t  uif_pending = (status & (1U << 0)) ? 1U : 0U;
    uint8_t  uif_consumed_by_capture = 0U;

    /* 1. Channel 1 Input Capture (PA6 / TIM3_CH1) */
    if (status & (1U << 1)) /* CC1IF */
    {
        uint32_t curr = TIM3->CH1CVR & 0xFFFFUL;
        uint32_t ovf = rpm_overflows;

        /* If UIF is also pending and curr < prev, the wrap happened right before
         * this capture edge and hasn't been added to rpm_overflows yet. */
        if (uif_pending && (curr < rpm_prev_capture))
        {
            ovf += 1UL;
            uif_consumed_by_capture = 1U;
        }

        rpm_pulses++;

        if (rpm_first_edge)
        {
            rpm_prev_capture = curr;
            rpm_first_edge = 0;
        }
        else
        {
            uint32_t ticks = RPM_Compute_Ticks(curr, rpm_prev_capture, ovf);
            if (ticks > 0)
            {
                uint32_t mhz = RPM_MHZ_SCALE / ticks;
                rpm_freq_mhz = mhz;
                rpm_value = (mhz * 6UL) / (100UL * RPM_PULSES_PER_REV);
            }
            rpm_prev_capture = curr;
        }

        rpm_overflows = 0;
        clear_mask &= ~(1U << 1);

        if (uif_consumed_by_capture)
        {
            clear_mask &= ~(1U << 0);
        }
    }

    /* 2. Timer Update / Overflow (UIF) */
    if (uif_pending && !uif_consumed_by_capture)
    {
        rpm_overflows++;

        if (rpm_overflows >= RPM_TIMEOUT_OVERFLOWS)
        {
            rpm_freq_mhz = 0;
            rpm_value = 0;
            rpm_first_edge = 1;
        }

        clear_mask &= ~(1U << 0);
    }

    if (clear_mask != 0xFFFFU)
    {
        TIM3->INTFR = clear_mask;
    }
}

void RPM_Init(void)
{
    uint32_t tim_clk = RPM_GetTimerClock_Hz();
    uint32_t psc = tim_clk / RPM_TICK_HZ;
    if (psc > 0)
    {
        psc -= 1U;
    }

    /* Enable TIM3 clock on APB1 and GPIOA clock on APB2 */
    RCC->APB1PCENR |= RCC_APB1Periph_TIM3;
    RCC->APB2PCENR |= RCC_APB2Periph_GPIOA;

    /* PA6 input configuration */
    GPIOA->CFGLR &= ~(0xFU << (6 * 4));
#if RPM_USE_INTERNAL_PULLUP
    GPIOA->CFGLR |=  (0x8U << (6 * 4)); /* Input with pull-up/pull-down */
    GPIOA->OUTDR |=  (1U << 6);        /* Pull-up selected */
#else
    GPIOA->CFGLR |=  (0x4U << (6 * 4)); /* Floating input */
#endif

    /* Stop TIM3 and configure prescaler + 16-bit auto-reload[cite: 2] */
    TIM3->CTLR1 &= ~(1U << 0);
    TIM3->PSC    = (uint16_t)psc;
    TIM3->ATRLR  = 0xFFFF;
    TIM3->CNT    = 0;

    /* CH1 -> Mapped to TI1 (CC1S = 01), IC1F = 0xF (strongest digital filter)[cite: 2] */
    TIM3->CHCTLR1 &= ~((0x3U << 0) | (0x3U << 2) | (0xFU << 4));
    TIM3->CHCTLR1 |=  ((0x1U << 0) | (0xFU << 4));

    /* Enable CH1 capture on falling edge (CC1E = 1, CC1P = 1)[cite: 2] */
    TIM3->CCER &= ~((1U << 0) | (1U << 1));
    TIM3->CCER |=  ((1U << 0) | (1U << 1));

    /* Load PSC/ATRLR via update event and clear UIF[cite: 2] */
    TIM3->SWEVGR |= (1U << 0);
    TIM3->INTFR   = (uint16_t)~(1U << 0);

    RPM_Reset();

    /* Enable Update (UIE) and CC1IE interrupts */
    TIM3->DMAINTENR |= ((1U << 0) | (1U << 1));

    NVIC_EnableIRQ(TIM3_IRQn);

    /* Start TIM3 */
    TIM3->CTLR1 |= (1U << 0);
}

void RPM_Reset(void)
{
    uint16_t saved_ie = TIM3->DMAINTENR;
    TIM3->DMAINTENR &= ~((1U << 0) | (1U << 1));

    rpm_prev_capture = 0;
    rpm_overflows = 0;
    rpm_freq_mhz = 0;
    rpm_value = 0;
    rpm_first_edge = 1;

    TIM3->CNT = 0;
    TIM3->INTFR = (uint16_t)~((1U << 0) | (1U << 1));
    TIM3->DMAINTENR = saved_ie;
}

uint32_t RPM_Get(void)
{
    return rpm_value;
}

uint32_t RPM_GetFreq_mHz(void)
{
    return rpm_freq_mhz;
}

uint32_t RPM_GetPulses(void)
{
    return rpm_pulses;
}

void RPM_ResetPulses(void)
{
    uint16_t saved_ie = TIM3->DMAINTENR;
    TIM3->DMAINTENR &= ~(1U << 1);

    rpm_pulses = 0;

    TIM3->DMAINTENR = saved_ie;
}