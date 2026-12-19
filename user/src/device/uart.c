#include <string.h>
#include <stdio.h>

#include "stm32f10x_usart.h"
#include "stm32f10x_gpio.h"
#include "stm32f10x_rcc.h"
#include "stm32f10x_dma.h"

#include "main.h"
#include "dma.h"

#define DEFAULT_BAUD 115200

/* 发送缓冲区 */
#define TX_BUF_SIZE  256
uint8_t g_tx_buffer[TX_BUF_SIZE];
static uint16_t s_send_counter = 0;
volatile uint8_t g_tx_busy_flag = 0; // 发送忙标志
/* 串口接收DMA缓存 */
#define RX_BUF_SIZE  256
uint8_t g_rx_dma_buf[RX_BUF_SIZE];      // DMA 搬运的目标缓冲区
volatile uint16_t rx_len = 0;         // 记录本次接收到的数据长度

static void uart_gpio_config(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA,ENABLE);//开时钟

    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;     //UART TX 推挽复用输出
    GPIO_InitStructure.GPIO_Pin  = GPIO_Pin_9;
    GPIO_InitStructure.GPIO_Speed=GPIO_Speed_50MHz;  
    GPIO_Init(GPIOA,&GPIO_InitStructure);

    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING; //UART RX 浮空输入
    GPIO_InitStructure.GPIO_Pin  = GPIO_Pin_10;
    GPIO_Init(GPIOA,&GPIO_InitStructure);
}

//static void UART_Config(void)
//{
//    USART_InitTypeDef USART_InitStructure;

//    RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1,ENABLE);
//    //配置波特率
//    USART_InitStructure.USART_BaudRate = BaudRate;
//    //硬件流控
//    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
//    //配置收发同时进行模式
//    USART_InitStructure.USART_Mode = USART_Mode_Rx | USART_Mode_Tx ;
//    //没有校验位
//    USART_InitStructure.USART_Parity = USART_Parity_No;
//    //一位停止位
//    USART_InitStructure.USART_StopBits = USART_StopBits_1 ;
//    //配置数据字长
//    USART_InitStructure.USART_WordLength = USART_WordLength_8b ;
//    USART_Init(USART1,&USART_InitStructure);

//    USART_Cmd(USART1,ENABLE);
//}

static void uart_config(void)
{
    NVIC_InitTypeDef NVIC_InitStructure;
    DMA_InitTypeDef DMA_InitStructure;
    USART_InitTypeDef USART_InitStructure;

//---------------------串口功能配置---------------------
	//打开串口对应的外设时钟  
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1 , ENABLE); 

    //初始化通用逻辑
    USART_InitStructure.USART_BaudRate = DEFAULT_BAUD;  
    USART_InitStructure.USART_WordLength = USART_WordLength_8b;  
    USART_InitStructure.USART_StopBits = USART_StopBits_1;  
    USART_InitStructure.USART_Parity = USART_Parity_No;  
    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;  
    USART_InitStructure.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;    
	//初始化串口 
    USART_Init(USART1,&USART_InitStructure);
    //串口中断配置
    //TXE发送中断,TC传输完成中断,RXNE接收中断,PE奇偶错误中断,可以是多个
    //USART_ITConfig(USART1,USART_IT_RXNE,ENABLE);  
    
    /*  使能 USART1 DMA 接收请求和 IDLE 中断 */
    USART_ITConfig(USART1, USART_IT_IDLE, ENABLE);  
    USART_DMACmd(USART1,USART_DMAReq_Tx,ENABLE);
    USART_DMACmd(USART1, USART_DMAReq_Rx, ENABLE);
    
	//配置UART1中断  
    NVIC_InitStructure.NVIC_IRQChannel = USART1_IRQn;               //通道设置为串口1中断  
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 6;       //中断占先等级0  
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 0;              //中断响应优先级0  
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;                 //打开中断  
    NVIC_Init(&NVIC_InitStructure);   
        
	/*  使能 DMA 通道和 USART */
    USART_Cmd(USART1, ENABLE);
    DMA_Cmd(DMA1_Channel5, ENABLE);
}

/* 串口1接收中断 */
void USART1_IRQHandler(void)                               
{
	portBASE_TYPE HigherPriorityTaskWoken = pdFALSE;
    
	if(USART_GetITStatus(USART1, USART_IT_IDLE) != RESET)
    {
        //清中断
    	uint32_t temp = USART1->SR;
    	temp = USART1->DR; //清USART_IT_IDLE标志
        (void)temp;
        
        //停止DMA工作
        DMA_Cmd(DMA1_Channel5, DISABLE);

        //计算本次接收的数据长度
		rx_len = RX_BUF_SIZE - DMA_GetCurrDataCounter(DMA1_Channel5);

        /* 数据处理或发信号量通知任务 */
        xSemaphoreGiveFromISR(g_xBinarySemaphore, &HigherPriorityTaskWoken);
        if(HigherPriorityTaskWoken == pdTRUE)
        {
            portYIELD_FROM_ISR(HigherPriorityTaskWoken);
        }

    } 
    else if (USART_GetITStatus(USART1, USART_IT_TC) != RESET)   //判断是否是 UART 发送完成中断
    {
        /* 1. 清除 UART 的 TC 中断标志 */
        USART_ClearITPendingBit(USART1, USART_IT_TC);
        
        /* 2. 关闭 UART 的 TC 中断 */
        USART_ITConfig(USART1, USART_IT_TC, DISABLE);
        
        /* 3. 此时数据真正从引脚发完了，执行你的业务逻辑
              比如：通知 FreeRTOS 任务等 */
        g_tx_busy_flag = 0;
    }
} 

void UART1_DMA_Send(uint8_t *str, uint16_t len)
{
    if (len == 0 || len > sizeof(g_tx_buffer)) return;

    /* 等待上一次发送完成 */
    while (g_tx_busy_flag == 1);
    
    s_send_counter = 0;
    
    while(*str != '\n')
    {
        g_tx_buffer[s_send_counter++] = *str;
        str++;
    }
    g_tx_buffer[s_send_counter++] = '\n';

    g_tx_busy_flag = 1; // 标记为忙

    //设置传输数据长度
	DMA_SetCurrDataCounter(DMA1_Channel4, s_send_counter);
    //使能通道4
	DMA_Cmd(DMA1_Channel4, ENABLE);
    
}

/* uart1重启接收 */
void uart1_restart_receive(void)
{
    /* 重置 DMA 计数器并重启 DMA 接收 */
    DMA_SetCurrDataCounter(DMA1_Channel5, RX_BUF_SIZE);
    DMA_Cmd(DMA1_Channel5, ENABLE);
}

void UART_Init(void)
{
    uart_gpio_config();
    uart_dma_config();
    uart_config();
}

