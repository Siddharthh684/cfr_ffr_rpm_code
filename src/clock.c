#include "ch32fun.h"
#include "clock.h"

void Clock_Init(void)
{
    /* 1. Switch SYSCLK back to HSI and turn OFF PLL before reconfiguring */
    RCC->CFGR0 &= ~RCC_SW;
    while ((RCC->CFGR0 & RCC_SWS) != 0);

    RCC->CTLR &= ~RCC_PLLON;
    while (RCC->CTLR & RCC_PLLRDY);

    /* 2. Enable 8 MHz HSE crystal */
    RCC->CTLR |= RCC_HSEON;
    while (!(RCC->CTLR & RCC_HSERDY));

    /* 3. Configure PLL = HSE (8 MHz) x 9 = 72 MHz */
    RCC->CFGR0 &= ~RCC_PLLXTPRE;
    RCC->CFGR0 |= RCC_PLLSRC;
    RCC->CFGR0 &= ~(0xF << 18);
    RCC->CFGR0 |= (0x7 << 18);

    /* 4. AHB = 72 MHz, APB1 (PCLK1) = 72 MHz, APB2 (PCLK2) = 72 MHz */
    RCC->CFGR0 &= ~RCC_HPRE;
    RCC->CFGR0 &= ~RCC_PPRE1;
    RCC->CFGR0 &= ~RCC_PPRE2;

    /* 5. Enable PLL and switch SYSCLK to PLL */
    RCC->CTLR |= RCC_PLLON;
    while (!(RCC->CTLR & RCC_PLLRDY));

    RCC->CFGR0 &= ~RCC_SW;
    RCC->CFGR0 |= RCC_SW_PLL;
    while ((RCC->CFGR0 & RCC_SWS) != RCC_SWS_PLL);

    /* 6. Enable ADC1 (prescaler /6) and GPIOA clocks */
    RCC->CFGR0 |= (0x02 << 14);
    RCC->APB2PCENR |= (1 << 9) | (1 << 2);
}