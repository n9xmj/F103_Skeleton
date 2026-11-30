#ifndef UART_STREAM_FAMILY_F1_H_
#define UART_STREAM_FAMILY_F1_H_

/**
 * @file    uart_stream_family_f1.h
 * @brief   uart_stream family header: STM32F1.
 *
 * @details
 * Selected automatically by uart_stream.c when the CMSIS family macro
 * @c STM32F1 is defined. Part of the vendored module -- do not edit per
 * project; override with UART_STREAM_FAMILY_HEADER instead (see uart_stream.h).
 *
 * The F1 has the legacy USART IP (often called USARTv1, shared with F2/F4/L1):
 *   - one status register SR and one data register DR for both directions;
 *   - no FIFO, so "RX not empty" / "TX empty" mean exactly one byte;
 *   - no ICR. ORE/FE/NE/PE clear by the sequence "read SR, then read DR", and
 *     TC clears by writing 0 to it in SR;
 *   - no LPUART and no oversampling-by-8, so BRR is always USARTDIV x 16
 *     (mantissa[15:4] + fraction[3:0]), which is numerically fck / baud -- the
 *     same encoding the module already uses for a plain USART;
 *   - no per-instance clock mux: USART1 runs from PCLK2, every other instance
 *     from PCLK1.
 *
 * Errors on this IP are self-clearing in normal operation: the same "SR then
 * DR" sequence that clears them is exactly what the RX drain does. That is why
 * the service routine accumulates the error bits it sees on every status read
 * instead of testing only the last one -- on the F1 the last read would usually
 * show them already gone.
 */

/* Status, data */
#define UART_STREAM_REG_STATUS(p_x_reg)     ((p_x_reg)->SR)
#define UART_STREAM_REG_RX_DATA(p_x_reg)    ((p_x_reg)->DR)
#define UART_STREAM_REG_TX_DATA(p_x_reg)    ((p_x_reg)->DR)

/* Status bits */
#define UART_STREAM_SR_RXNE                 USART_SR_RXNE
#define UART_STREAM_SR_TXE                  USART_SR_TXE
#define UART_STREAM_SR_TC                   USART_SR_TC
#define UART_STREAM_SR_ERRORS               (USART_SR_ORE | USART_SR_FE | USART_SR_NE | USART_SR_PE)

/* CR1 interrupt enables */
#define UART_STREAM_CR1_RXNEIE              USART_CR1_RXNEIE
#define UART_STREAM_CR1_TXEIE               USART_CR1_TXEIE

/* Divisor encoding: neither LPUART nor OVER8 exists on this IP. */
#define UART_STREAM_IS_LPUART(p_x_reg)      ((void) (p_x_reg), 0)
#define UART_STREAM_IS_OVER8(p_x_reg)       ((void) (p_x_reg), 0)

/**
 * @brief Clear ORE/FE/NE/PE with the reference-manual sequence: read SR, then DR.
 *
 * The DR read discards whatever is in the receive buffer. That is only reached
 * with an error already flagged, where the byte is lost or corrupt anyway; a
 * byte arriving in the few cycles between the two reads would be lost with it.
 */
static inline void v_uart_stream_family_clear_errors(USART_TypeDef *p_x_reg)
{
    (void) p_x_reg->SR;
    (void) p_x_reg->DR;
}

/**
 * @brief Clear the transmission-complete flag by writing 0 to it.
 *
 * SR's other writable flags are rc_w0 as well, so writing 1 to them leaves them
 * alone -- the same idiom as the HAL's __HAL_UART_CLEAR_FLAG on this family.
 */
static inline void v_uart_stream_family_clear_tc(USART_TypeDef *p_x_reg)
{
    p_x_reg->SR = ~USART_SR_TC;
}

/** @brief Kernel clock (Hz): USART1 is on APB2, everything else on APB1. */
static inline uint32_t u32_uart_stream_family_kernel_clock(USART_TypeDef *p_x_reg)
{
    return (p_x_reg == USART1) ? HAL_RCC_GetPCLK2Freq() : HAL_RCC_GetPCLK1Freq();
}

#endif /* UART_STREAM_FAMILY_F1_H_ */
