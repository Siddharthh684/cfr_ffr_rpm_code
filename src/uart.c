#include "uart.h"
#include "ch32fun.h"
#include <stdint.h>

void uart_init(void)
{
    /* Enable GPIOA (APB2) and USART2 (APB1) peripheral clocks */
    RCC->APB2PCENR |= RCC_APB2Periph_GPIOA;
    RCC->APB1PCENR |= RCC_APB1Periph_USART2;

    /* PA2 -> USART2_TX: Alternate Function Push-Pull, 10 MHz output */
    GPIOA->CFGLR &= ~(0xF << 8);
    GPIOA->CFGLR |=  (0x9 << 8);

    /* PA3 -> USART2_RX: Floating input */
    GPIOA->CFGLR &= ~(0xF << 12);
    GPIOA->CFGLR |=  (0x4 << 12);

    /* Disable USART2 before changing configuration */
    USART2->CTLR1 &= ~(1U << 13);

    /* 8 data bits (M = 0), no parity (PCE = 0) */
    USART2->CTLR1 &= ~(1U << 12);
    USART2->CTLR1 &= ~(1U << 10);

    /* 1 stop bit (STOP[1:0] = 00 in bits [13:12]) */
    USART2->CTLR2 &= ~(0x3U << 12);

    /* 115200 baud at 72 MHz PCLK1: 72,000,000 / (16 * 9600) = 468.75 -> Mantissa 468 (0x1D4), Fraction 12 (0xC) */
    USART2->BRR &= ~0xFFFFU;
    USART2->BRR |= (0x27U << 4) | 0x1U;

    /* Enable USART2 (UE), Transmitter (TE), and Receiver (RE) */
    USART2->CTLR1 |= (1U << 13) | (1U << 3) | (1U << 2);
}

void print_string(const char *str)
{
    while (*str)
    {
        /* Wait until Transmit Data Register Empty (TXE, bit 7 in STATR) is set */
        while (!(USART2->STATR & (1U << 7)));

        /* Write character to DATAR */
        USART2->DATAR = (uint8_t)(*str++);
    }
}