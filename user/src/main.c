#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "stm32f10x.h"
#include "stm32f10x_dma.h"

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
#include "stream_buffer.h"

#include "uart.h"
#include "gpio.h"

SemaphoreHandle_t xBinarySemaphore = NULL;

StreamBufferHandle_t sb;
#define STREAM_BUFFER_LEN   256
#define DATA_BUFSIZE    100

xTaskHandle adc_task_handle;


void vApplicationTickHook( void )
{
    //static portBASE_TYPE count = 0;
    //portBASE_TYPE xHigherPriorityTaskWoken = pdFALSE;

}

void vApplicationStackOverflowHook( TaskHandle_t xTask, char * pcTaskName )
{
    printf("[%s]stack overflow happened!!!\n", pcTaskName);
    vTaskSuspendAll();
}

// 函数名必须与启动文件向量表完全一致
void TIM6_IRQHandler(void)
{
    // 纯软中断没有外设标志位，NVIC 挂起位在进入 ISR 时由硬件自动清除，
    // 不需要也不能去清任何外设标志（如 TIM_ClearITPendingBit 没必要调用）    
    // 软中断只做"短小精悍"的事：置标志、发信号量，耗时逻辑留给任务/主循环
    
}

void SoftIRQ_Init(void)
{
    NVIC_InitTypeDef NVIC_InitStruct;
    // 抢占优先级建议设为 0（最高）；子优先级随意
    NVIC_InitStruct.NVIC_IRQChannel              = TIM6_IRQn;
    // 抢占优先级设为 0（最高）
    // 注意：该数值仅适用于本例的优先级分组方式。若工程采用其他分组方式，
    // 应确保该中断不会抢占系统关键中断（如 SysTick、FreeRTOS 相关中断等）。
    NVIC_InitStruct.NVIC_IRQChannelPreemptionPriority = 7;   // 抢占优先级
    // 子优先级随意
    NVIC_InitStruct.NVIC_IRQChannelSubPriority   = 0;        // 子优先级
    // 使能该中断通道
    NVIC_InitStruct.NVIC_IRQChannelCmd           = ENABLE;   // 使能通道

    NVIC_Init(&NVIC_InitStruct);
}

void SoftIRQ_Trigger(void)
{
    // 置 TIM6 的挂起位 → 当前指令执行完即进入 ISR
    // Cortex-M3 下，主线程中调用通常约 12 个时钟周期后进入 ISR；
    // 若在当前 ISR 中调用，挂起位仅“排队”，需等当前 ISR 返回主线程后才进入。
    // 因此它只是“请求调度一次”，不能保证立即切换。
    NVIC_SetPendingIRQ(TIM6_IRQn);   // 内核级函数，CMSIS 提供
}

//负责软件触发中断的任务
static void swirq_trig_task(void *pvParameters)
{
    portTickType xLastWakeTime = xTaskGetTickCount();
    TickType_t ticks_to_wait = pdMS_TO_TICKS(500); //1s
    
    for( ;; )
    {
        printf("device ready about to trigger\n");
        SoftIRQ_Trigger();
        
        xTaskDelayUntil(&xLastWakeTime, ticks_to_wait); //周期执行
    }
}

/* 串口处理任务 */
static void serial_task(void *pvParameters)
{
    uint8_t data_buf[RX_BUF_SIZE];
    TickType_t stream_buf_wait_ticks = pdMS_TO_TICKS(100);
    uint8_t data_len;
    
    for( ;; )
    {
        xSemaphoreTake(xBinarySemaphore, portMAX_DELAY);

        //串口回显
        rx_len--;
        rx_dma_buf[rx_len++] = '\r';
        rx_dma_buf[rx_len++] = '\n';
        UART1_DMA_Send(rx_dma_buf, rx_len);

        //处理数据
        rx_dma_buf[rx_len-2] = '\0';
        memcpy(data_buf, rx_dma_buf, --rx_len);
    	data_len = xStreamBufferSend(sb, data_buf, rx_len, stream_buf_wait_ticks);
        printf("11111111111\n");

        //清理工作
        memset(rx_dma_buf, 0x00, RX_BUF_SIZE);
        rx_len = 0;

        uart1_restart_receive();
    }
}

/**
  * @brief  Function implementing the defaultTask thread.
  * @param  argument: Not used
  * @retval None
  */

#define FLAG_START_ADC   0x01
#define FLAG_STOP_ADC    0x02
void parse_uartcmd(void *buf)
{
    uint8_t *cmd = (uint8_t *)buf;    
    
    if(!strncmp(cmd, "startadc", strlen("startadc")))
    {
        printf("44444444444444444\n");        
        xTaskNotify(adc_task_handle, FLAG_START_ADC, eSetBits);
    }
    else if(!strncmp(cmd, "endadc", strlen("endadc")))
    {
        xTaskNotify(adc_task_handle, FLAG_STOP_ADC, eSetBits);
    }
    else if(!strncmp(cmd, "unit test", strlen("unit test")))
    {
        
    }
}

//负责置位事件位的任务
static void cmdparse_task(void *pvParameters)
{    
    uint8_t data_buf[DATA_BUFSIZE] = {0};
    uint8_t data_len = 0;

    for(;;)
    {
    	data_len = xStreamBufferReceive(sb, data_buf, DATA_BUFSIZE, portMAX_DELAY);
        printf("2222222222222222\n");
        if(data_buf[data_len-1] == '\0')    
        {
            printf("33333333333333\n");
            parse_uartcmd(data_buf);
        }
    }
}

//
void adc_task(void *pvParameters)
{
    uint32_t value;

    for(;;)
    {        
        xTaskNotifyWaitIndexed(0, 0, FLAG_START_ADC|FLAG_STOP_ADC, &value, portMAX_DELAY);
        printf("555555555555555\n");
        if ((value & FLAG_START_ADC) != 0)
        {
            printf("收到ADC启动命令\n");
        }
        if ((value & FLAG_STOP_ADC) != 0)
        {
           printf("收到ADC暂停命令\n");
        }
    }
}

int main(void)
{
    //设置NVIC中断优先级分组为组4
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_4);

    UART_Init();
    //OS init
    //......
    //printf("1234567890\n");
    //SoftIRQ_Init(); //初始化软中断

    xBinarySemaphore = xSemaphoreCreateBinary();
    if(xBinarySemaphore == NULL)
    {
        printf("create binary semaphore failed!!!\n");
    }

    sb = xStreamBufferCreate(STREAM_BUFFER_LEN, 1);
    if(sb == NULL)
    {
        printf("create stream buffer failed!!!\n");
    }
    
    //xTaskCreate(swirq_trig_task, "swirq_trig", 150, NULL, 1, NULL);
    
    xTaskCreate(serial_task,  "serial",     150, NULL, 2, NULL);
    xTaskCreate(cmdparse_task,"cmd parse",  150, NULL, 1, NULL);        
    xTaskCreate(adc_task,     "adc",        150, NULL, 1, &adc_task_handle);

    //启动调度器
    vTaskStartScheduler();

    while(1)
    {
        ;
    }
		
	return 0;
}


