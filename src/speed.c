#include "speed.h"
#include "ch32fun.h"
#include <stdint.h>
#include "funconfig.h"
/* Target 100 kHz timer tick (10 us per tick) */
#define SPEED_TICK_HZ           100000UL
#define SPEED_MHZ_SCALE         100000000UL /* 100,000 Hz * 1000 mHz/Hz */
#define SPEED_TIMER_MAX_COUNT   65536UL
#define SPEED_TIMEOUT_OVERFLOWS 2UL

/* Channel 1 (PA0 / TIM2_CH1) state */
static volatile uint32_t ch1_prev_capture = 0;
static volatile uint32_t ch1_overflows = 0;
static volatile uint32_t ch1_freq_mhz = 0;
static volatile uint32_t ch1_pulses = 0;
static volatile uint8_t  ch1_first_edge = 1;

/* Channel 2 (PA1 / TIM2_CH2) state */
static volatile uint32_t ch2_prev_capture = 0;
static volatile uint32_t ch2_overflows = 0;
static volatile uint32_t ch2_freq_mhz = 0;
static volatile uint32_t ch2_pulses = 0;
static volatile uint8_t  ch2_first_edge = 1;

static uint32_t Compute_Elapsed_Ticks(uint32_t curr, uint32_t prev, uint32_t overflows)
{
    if (curr >= prev)
    {
        return (overflows * SPEED_TIMER_MAX_COUNT) + (curr - prev);
    }
    else
    {
        if (overflows == 0)
        {
            return 0;
        }
        return ((overflows - 1UL) * SPEED_TIMER_MAX_COUNT) +
               (SPEED_TIMER_MAX_COUNT - prev) + curr;
    }
}

void TIM2_IRQHandler(void) __attribute__((interrupt));
void TIM2_IRQHandler(void)
{
    uint16_t status = TIM2->INTFR;
    uint16_t clear_mask = 0xFFFFU;

    /* 1. Channel 1 Capture (PA0 / TIM2_CH1) */
    if (status & (1U << 1)) /* CC1IF */
    {
        uint32_t curr = TIM2->CH1CVR & 0xFFFFUL;
        uint32_t ovf = ch1_overflows;

        /* If UIF also fired on this same interrupt and counter wrapped past curr,
         * the wrap occurred after the capture edge, so exclude that wrap. */
        if ((status & (1U << 0)) && (ovf > 0) && (curr < ch1_prev_capture))
        {
            ovf--;
        }

        ch1_pulses++;

        if (ch1_first_edge)
        {
            ch1_prev_capture = curr;
            ch1_first_edge = 0;
        }
        else
        {
            uint32_t ticks = Compute_Elapsed_Ticks(curr, ch1_prev_capture, ovf);
            if (ticks > 0)
            {
                ch1_freq_mhz = SPEED_MHZ_SCALE / ticks;
            }
            ch1_prev_capture = curr;
        }

        ch1_overflows = 0;
        clear_mask &= ~(1U << 1);
    }

    /* 2. Channel 2 Capture (PA1 / TIM2_CH2) */
    if (status & (1U << 2)) /* CC2IF */
    {
        uint32_t curr = TIM2->CH2CVR & 0xFFFFUL;
        uint32_t ovf = ch2_overflows;

        if ((status & (1U << 0)) && (ovf > 0) && (curr < ch2_prev_capture))
        {
            ovf--;
        }

        ch2_pulses++;

        if (ch2_first_edge)
        {
            ch2_prev_capture = curr;
            ch2_first_edge = 0;
        }
        else
        {
            uint32_t ticks = Compute_Elapsed_Ticks(curr, ch2_prev_capture, ovf);
            if (ticks > 0)
            {
                ch2_freq_mhz = SPEED_MHZ_SCALE / ticks;
            }
            ch2_prev_capture = curr;
        }

        ch2_overflows = 0;
        clear_mask &= ~(1U << 2);
    }

    /* 3. Timer Update / Overflow (UIF) */
    if (status & (1U << 0)) /* UIF */
    {
        ch1_overflows++;
        ch2_overflows++;

        if (ch1_overflows >= SPEED_TIMEOUT_OVERFLOWS)
        {
            ch1_freq_mhz = 0;
            ch1_first_edge = 1;
        }

        if (ch2_overflows >= SPEED_TIMEOUT_OVERFLOWS)
        {
            ch2_freq_mhz = 0;
            ch2_first_edge = 1;
        }

        clear_mask &= ~(1U << 0);
    }

    /* Write 0 only to handled flag bits without touching newly set bits */
    if (clear_mask != 0xFFFFU)
    {
        TIM2->INTFR = clear_mask;
    }
}

void Speed_Init(void)
{
    uint32_t psc = (FUNCONF_SYSTEM_CORE_CLOCK / SPEED_TICK_HZ);
    if (psc > 0)
    {
        psc -= 1U;
    }

    RCC->APB1PCENR |= RCC_APB1Periph_TIM2;
    RCC->APB2PCENR |= RCC_APB2Periph_GPIOA;

    /* PA0 and PA1 -> Input with pull-up (0x8 + OUTDR bit) */
    GPIOA->CFGLR &= ~((0xFU << 0) | (0xFU << 4));
    GPIOA->CFGLR |=  ((0x8U << 0) | (0x8U << 4));
    GPIOA->OUTDR |=  ((1U << 0) | (1U << 1));

    /* Stop TIM2 and configure prescaler + auto-reload */
    TIM2->CTLR1 &= ~(1U << 0);
    TIM2->PSC    = (uint16_t)psc;
    TIM2->ATRLR  = 0xFFFF;
    TIM2->CNT    = 0;

    /* CH1 -> TI1 input, IC1F = 0x3 (8-sample digital filter) */
    TIM2->CHCTLR1 &= ~((0x3U << 0) | (0x3U << 2) | (0xFU << 4));
    TIM2->CHCTLR1 |=  ((0x1U << 0) | (0x3U << 4));

    /* CH2 -> TI2 input, IC2F = 0x3 (8-sample digital filter) */
    TIM2->CHCTLR1 &= ~((0x3U << 8) | (0x3U << 10) | (0xFU << 12));
    TIM2->CHCTLR1 |=  ((0x1U << 8) | (0x3U << 12));

    /* Enable CH1 and CH2 capture on falling edge */
    TIM2->CCER &= ~((1U << 0) | (1U << 1) | (1U << 4) | (1U << 5));
    TIM2->CCER |=  ((1U << 0) | (1U << 1) | (1U << 4) | (1U << 5));

    /* Load PSC/ATRLR via update event and clear UIF */
    TIM2->SWEVGR |= (1U << 0);
    TIM2->INTFR   = (uint16_t)~(1U << 0);

    Speed_Reset();

    /* Enable UIE, CC1IE, and CC2IE */
    TIM2->DMAINTENR |= ((1U << 0) | (1U << 1) | (1U << 2));

    NVIC_EnableIRQ(TIM2_IRQn);

    /* Start TIM2 */
    TIM2->CTLR1 |= (1U << 0);
}

void Speed_Reset(void)
{
    uint16_t saved_ie = TIM2->DMAINTENR;
    TIM2->DMAINTENR &= ~((1U << 0) | (1U << 1) | (1U << 2));

    ch1_prev_capture = 0;
    ch1_overflows = 0;
    ch1_freq_mhz = 0;
    ch1_first_edge = 1;

    ch2_prev_capture = 0;
    ch2_overflows = 0;
    ch2_freq_mhz = 0;
    ch2_first_edge = 1;

    TIM2->CNT = 0;
    TIM2->INTFR = (uint16_t)~((1U << 0) | (1U << 1) | (1U << 2));
    TIM2->DMAINTENR = saved_ie;
}

uint32_t Speed_GetCh1_mHz(void)
{
    return ch1_freq_mhz;
}

uint32_t Speed_GetCh2_mHz(void)
{
    return ch2_freq_mhz;
}

uint32_t Speed_GetCh1_Pulses(void)
{
    return ch1_pulses;
}

uint32_t Speed_GetCh2_Pulses(void)
{
    return ch2_pulses;
}

void Speed_Reset_Pulses(void)
{
    uint16_t saved_ie = TIM2->DMAINTENR;
    TIM2->DMAINTENR &= ~((1U << 1) | (1U << 2));

    ch1_pulses = 0;
    ch2_pulses = 0;

    TIM2->DMAINTENR = saved_ie;
}

uint32_t Speed_mHzToRPM(uint32_t freq_mhz, uint32_t pulses_per_rev)
{
    if (pulses_per_rev == 0)
    {
        return 0;
    }
    /* (mHz * 60) / (1000 * pulses_per_rev) = (mHz * 6) / (100 * pulses_per_rev) */
    return (freq_mhz * 6UL) / (100UL * pulses_per_rev);
}