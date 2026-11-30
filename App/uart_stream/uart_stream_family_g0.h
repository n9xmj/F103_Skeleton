#ifndef UART_STREAM_FAMILY_G0_H_
#define UART_STREAM_FAMILY_G0_H_

/**
 * @file    uart_stream_family_g0.h
 * @brief   uart_stream family header: STM32G0.
 *
 * @details
 * Selected automatically by uart_stream.c when the CMSIS family macro
 * @c STM32G0 is defined. Part of the vendored module -- do not edit per
 * project; override with UART_STREAM_FAMILY_HEADER instead (see uart_stream.h).
 *
 * The register surface is the shared FIFO-capable USART IP. What is G0-specific
 * is the kernel-clock map: USART1/2/3 and LPUART1/2 have an independent clock
 * mux (where the part has them); USART4/5/6 always run from PCLK.
 */

#include "uart_stream_usart_fifo.h"

/** @brief Kernel clock (Hz) feeding a USART/LPUART instance on the STM32G0. */
static inline uint32_t u32_uart_stream_family_kernel_clock(USART_TypeDef *p_x_reg)
{
    uint32_t u32_sel = 0U;

    if (p_x_reg == USART1)              { u32_sel = RCC_PERIPHCLK_USART1;  }
    else if (p_x_reg == USART2)         { u32_sel = RCC_PERIPHCLK_USART2;  }
#if defined(USART3) && defined(RCC_PERIPHCLK_USART3)
    else if (p_x_reg == USART3)         { u32_sel = RCC_PERIPHCLK_USART3;  }
#endif
#if defined(LPUART1)
    else if (p_x_reg == LPUART1)        { u32_sel = RCC_PERIPHCLK_LPUART1; }
#endif
#if defined(LPUART2)
    else if (p_x_reg == LPUART2)        { u32_sel = RCC_PERIPHCLK_LPUART2; }
#endif
    else                                { u32_sel = 0U;                   }

    return (u32_sel != 0U) ? HAL_RCCEx_GetPeriphCLKFreq(u32_sel)
                           : HAL_RCC_GetPCLK1Freq();
}

#endif /* UART_STREAM_FAMILY_G0_H_ */
