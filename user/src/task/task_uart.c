#include <stdio.h>
#include <string.h>

#include "main.h"
#include "device.h"

#define FLAG_START_ADC   0x01
#define FLAG_STOP_ADC    0x02

#define START_MOTOR     0x01
#define STOP_MOTOR      0x02

#define DATA_BUFSIZE    100

/* 串口处理任务 */
void serial_task(void *pvParameters)
{
    uint8_t data_buf[RX_BUF_SIZE];
    TickType_t stream_buf_wait_ticks = pdMS_TO_TICKS(100);
    uint8_t data_len;
    
    for( ;; )
    {
        xSemaphoreTake(g_xBinarySemaphore, portMAX_DELAY);

        //串口回显
        rx_len--;
        g_rx_dma_buf[rx_len++] = '\r';
        g_rx_dma_buf[rx_len++] = '\n';
        UART1_DMA_Send(g_rx_dma_buf, rx_len);

        //处理数据
        g_rx_dma_buf[rx_len-2] = '\0';
        memcpy(data_buf, g_rx_dma_buf, --rx_len);
    	data_len = xStreamBufferSend(g_sb, data_buf, rx_len, stream_buf_wait_ticks);
        printf("11111111111\n");

        //清理工作
        memset(g_rx_dma_buf, 0x00, RX_BUF_SIZE);
        rx_len = 0;

        uart1_restart_receive();
    }
}
     
void parse_uartcmd(void *buf)
{
    uint8_t *cmd = (uint8_t *)buf;    
    
    if(!strncmp((const char *)cmd, "startadc", strlen("startadc")))
    {
        printf("44444444444444444\n");        
        xTaskNotifyIndexed(g_adc_task_handle, 1, FLAG_START_ADC, eSetBits);
    }
    else if(!strncmp((const char *)cmd, "endadc", strlen("endadc")))
    {
        xTaskNotifyIndexed(g_adc_task_handle, 1, FLAG_STOP_ADC, eSetBits);
    }
    else if(!strncmp((const char *)cmd, "startmotor", strlen("startmotor")))
    {
        
        xTaskNotifyIndexed(g_motor_task_handle, 1, START_MOTOR, eSetBits);
    }
    else if(!strncmp((const char *)cmd, "endmotor", strlen("endmotor")))
    {        
        xTaskNotifyIndexed(g_motor_task_handle, 1, STOP_MOTOR, eSetBits);
    }
}

//负责置位事件位的任务
void cmdparse_task(void *pvParameters)
{    
    uint8_t data_buf[DATA_BUFSIZE] = {0};
    uint8_t data_len = 0;

    for(;;)
    {
    	data_len = xStreamBufferReceive(g_sb, data_buf, DATA_BUFSIZE, portMAX_DELAY);
        printf("2222222222222222\n");
        if(data_buf[data_len-1] == '\0')    
        {
            printf("33333333333333\n");
            parse_uartcmd(data_buf);
        }
    }
}

