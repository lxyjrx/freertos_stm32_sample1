#ifndef UART_H
#define UART_H

/* 发送缓冲区 */
#define TX_BUF_SIZE  256
extern uint8_t tx_buffer[TX_BUF_SIZE];
extern volatile uint8_t tx_busy_flag; // 发送忙标志
/* 串口接收DMA缓存 */
#define RX_BUF_SIZE  256
extern uint8_t rx_dma_buf[RX_BUF_SIZE];      // DMA 搬运的目标缓冲区
extern volatile uint16_t rx_len;         // 记录本次接收到的数据长度

void UART1_DMA_Send(uint8_t *str, uint16_t len);
void uart1_restart_receive(void);
void UART_Init(void);

#endif
