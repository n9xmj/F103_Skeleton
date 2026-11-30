#ifndef UART_STREAM_FAMILY_WL_H_
#define UART_STREAM_FAMILY_WL_H_

/**
 * @file    uart_stream_family_wl.h
 * @brief   uart_stream family header: STM32WL (WLE5/WLE4 and the dual-core WL55/WL54).
 *
 * @details
 * Selected automatically by uart_stream.c when the CMSIS family macro
 * @c STM32WL is defined. Part of the vendored module -- do not edit per
 * project; override with UART_STREAM_FAMILY_HEADER instead (see uart_stream.h).
 *
 * Same FIFO-capable USART IP as the G0/G4. Every UART on the WL -- USART1,
 * USART2 and LPUART1 -- has an independent kernel-clock mux. On the dual-core
 * parts this header serves whichever core binds the UART; the peripherals and
 * their clock muxes are shared, and only the core's own NVIC vector numbers
 * differ, which the per-part target table already carries.
 */

#include "uart_stream_usart_fifo.h"

/** @brief Kernel clock (Hz) feeding a USART/LPUART instance on the STM32WL. */
static inline uint32_t u32_uart_stream_family_kernel_clock(USART_TypeDef *p_x_reg)
{
    uint32_t u32_sel = 0U;

    if (p_x_reg == USART1)              { u32_sel = RCC_PERIPHCLK_USART1;  }
    else if (p_x_reg == USART2)         { u32_sel = RCC_PERIPHCLK_USART2;  }
#if defined(LPUART1)
    else if (p_x_reg == LPUART1)        { u32_sel = RCC_PERIPHCLK_LPUART1; }
#endif
    else                                { u32_sel = 0U;                   }

    return (u32_sel != 0U) ? HAL_RCCEx_GetPeriphCLKFreq(u32_sel)
                           : HAL_RCC_GetPCLK1Freq();
}

#endif /* UART_STREAM_FAMILY_WL_H_ */
