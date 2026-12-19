#ifndef UART_H
#define UART_H

/* 发送缓冲区 */
#define TX_BUF_SIZE  256
extern uint8_t g_tx_buffer[TX_BUF_SIZE];

/* 串口接收DMA缓存 */
#define RX_BUF_SIZE  256
extern uint8_t g_rx_dma_buf[RX_BUF_SIZE];      // DMA 搬运的目标缓冲区

#endif
