#ifndef UART_STREAM_USART_FIFO_H_
#define UART_STREAM_USART_FIFO_H_

/**
 * @file    uart_stream_usart_fifo.h
 * @brief   uart_stream register surface for the FIFO-capable USART IP.
 *
 * @details
 * INTERNAL to the uart_stream module -- not a family header itself, and never
 * selected directly. Families built on this IP (G0, G4, and also C0/L4+/L5/U5/
 * H5/H7/WB/WL) include it from their own uart_stream_family_<fam>.h, which then
 * adds the one thing this IP does NOT fix across families: which instances have
 * an independent kernel-clock mux (u32_uart_stream_family_kernel_clock).
 *
 * The register model: ISR (status), RDR/TDR (data), ICR (write-1-to-clear),
 * FIFO-era bit names (RXNE_RXFNE, TXE_TXFNF, *IE_*FNEIE). Error and TC flags are
 * sticky until cleared through ICR, so clearing is a single write that cannot
 * disturb reception.
 *
 * The contract every family header satisfies is listed in uart_stream.c, at the
 * family-header selector.
 */

/* Status, data */
#define UART_STREAM_REG_STATUS(p_x_reg)     ((p_x_reg)->ISR)
#define UART_STREAM_REG_RX_DATA(p_x_reg)    ((p_x_reg)->RDR)
#define UART_STREAM_REG_TX_DATA(p_x_reg)    ((p_x_reg)->TDR)

/* Status bits */
#define UART_STREAM_SR_RXNE                 USART_ISR_RXNE_RXFNE
#define UART_STREAM_SR_TXE                  USART_ISR_TXE_TXFNF
#define UART_STREAM_SR_TC                   USART_ISR_TC
#define UART_STREAM_SR_ERRORS               (USART_ISR_ORE | USART_ISR_FE | USART_ISR_NE | USART_ISR_PE)

/* CR1 interrupt enables */
#define UART_STREAM_CR1_RXNEIE              USART_CR1_RXNEIE_RXFNEIE
#define UART_STREAM_CR1_TXEIE               USART_CR1_TXEIE_TXFNFIE

/* Divisor encoding: LPUART instances use a 256x fixed-point BRR; USARTs may run
 * oversampling-by-8, which packs BRR differently. */
#define UART_STREAM_IS_LPUART(p_x_reg)      (IS_LPUART_INSTANCE(p_x_reg))
#define UART_STREAM_IS_OVER8(p_x_reg)       (((p_x_reg)->CR1 & USART_CR1_OVER8) != 0U)

/** @brief Clear ORE/FE/NE/PE. One ICR write; the RX FIFO is untouched. */
static inline void v_uart_stream_family_clear_errors(USART_TypeDef *p_x_reg)
{
    p_x_reg->ICR = (USART_ICR_ORECF | USART_ICR_FECF | USART_ICR_NECF | USART_ICR_PECF);
}

/** @brief Clear the transmission-complete flag. */
static inline void v_uart_stream_family_clear_tc(USART_TypeDef *p_x_reg)
{
    p_x_reg->ICR = USART_ICR_TCCF;
}

#endif /* UART_STREAM_USART_FIFO_H_ */
