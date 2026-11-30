#ifndef UART_STREAM_FAMILY_G4_H_
#define UART_STREAM_FAMILY_G4_H_

/**
 * @file    uart_stream_family_g4.h
 * @brief   uart_stream family header: STM32G4.
 *
 * @details
 * Selected automatically by uart_stream.c when the CMSIS family macro
 * @c STM32G4 is defined. Part of the vendored module -- do not edit per
 * project; override with UART_STREAM_FAMILY_HEADER instead (see uart_stream.h).
 *
 * Same FIFO-capable USART IP as the G0. Unlike the G0, every UART on the G4 has
 * an independent kernel-clock mux, UART4/UART5 included.
 */

#include "uart_stream_usart_fifo.h"

/** @brief Kernel clock (Hz) feeding a USART/UART/LPUART instance on the STM32G4. */
static inline uint32_t u32_uart_stream_family_kernel_clock(USART_TypeDef *p_x_reg)
{
    uint32_t u32_sel = 0U;

    if (p_x_reg == USART1)              { u32_sel = RCC_PERIPHCLK_USART1;  }
    else if (p_x_reg == USART2)         { u32_sel = RCC_PERIPHCLK_USART2;  }
#if defined(USART3)
    else if (p_x_reg == USART3)         { u32_sel = RCC_PERIPHCLK_USART3;  }
#endif
#if defined(UART4)
    else if (p_x_reg == UART4)          { u32_sel = RCC_PERIPHCLK_UART4;   }
#endif
#if defined(UART5)
    else if (p_x_reg == UART5)          { u32_sel = RCC_PERIPHCLK_UART5;   }
#endif
#if defined(LPUART1)
    else if (p_x_reg == LPUART1)        { u32_sel = RCC_PERIPHCLK_LPUART1; }
#endif
    else                                { u32_sel = 0U;                   }

    return (u32_sel != 0U) ? HAL_RCCEx_GetPeriphCLKFreq(u32_sel)
                           : HAL_RCC_GetPCLK1Freq();
}

#endif /* UART_STREAM_FAMILY_G4_H_ */
