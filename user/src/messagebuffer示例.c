#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "stm32f10x.h"

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
#include "message_buffer.h"

typedef struct {
    uint16_t cmd;
    uint8_t  value;
} CtrlMsg_t;

#define MSG_BUF_SIZE   (10*(sizeof(CtrlMsg_t)+4))   //每条消息总长度为 x+4

MessageBufferHandle_t mb_handle;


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
    portBASE_TYPE HigherPriorityTaskWoken = pdFALSE;
    CtrlMsg_t msg;
    static uint8_t irq_count = 0;

    irq_count++;
    msg.cmd = 0x0+irq_count;
    msg.value = 0x22+irq_count;
    if(irq_count == 4)
    {
        irq_count = 0;
    }
    xMessageBufferSendFromISR(mb_handle, (const void *)&msg, sizeof(msg), &HigherPriorityTaskWoken);

    if(HigherPriorityTaskWoken == pdTRUE)
    {
        portYIELD_FROM_ISR(HigherPriorityTaskWoken);
    }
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

/* 软件触发中断 */
void SoftIRQ_Trigger(void)
{
    // 置 TIM6 的挂起位 → 当前指令执行完即进入 ISR
    // Cortex-M3 下，主线程中调用通常约 12 个时钟周期后进入 ISR；
    // 若在当前 ISR 中调用，挂起位仅“排队”，需等当前 ISR 返回主线程后才进入。
    // 因此它只是“请求调度一次”，不能保证立即切换。
    NVIC_SetPendingIRQ(TIM6_IRQn);   // 内核级函数，CMSIS 提供
}

/* 软中断产生任务 */
static void swirq_trig_task(void *pvParameters)
{
    portTickType xLastWakeTime = xTaskGetTickCount();
    TickType_t ticks_to_wait = pdMS_TO_TICKS(50); //1s
    
    for( ;; )
    {
        SoftIRQ_Trigger();
        
        xTaskDelayUntil(&xLastWakeTime, ticks_to_wait); //周期执行
    }
}

#define MAX_RECE_MSG_COUNT   10
/* 消息处理任务 */
static void msg_handler(void * pvParameters)
{    
    //portTickType xLastWakeTime = xTaskGetTickCount();
    //TickType_t ticks_to_wait = pdMS_TO_TICKS(200);  //200ms
    CtrlMsg_t msg_buf[MAX_RECE_MSG_COUNT] = {0};    //最多缓存10个消息
    size_t len;
    
    for (;;)
    {
        for(int i=0; i<MAX_RECE_MSG_COUNT; i++)
        {   
            len = xMessageBufferReceive(mb_handle, (void *)(msg_buf+i), sizeof(msg_buf), portMAX_DELAY);
            if(len > 0)
            {                    
                printf("len:%d, cmd:%#x, value:%#x\n", (int)len, msg_buf[i].cmd, msg_buf[i].value);
            }
            else    //接收缓冲区不够大会直接返回0,并死循环
            {
                printf("rece buf size not enough!!!\n");
            }
        }

        //xTaskDelayUntil(&xLastWakeTime, ticks_to_wait);
    }
}

int main(void)
{
    //设置NVIC中断优先级分组为组4
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_4);
    //UART_Init();
    //OS init
    //......
    //printf("1234567890\n");
    SoftIRQ_Init(); //初始化软中断
    
    mb_handle = xMessageBufferCreate(MSG_BUF_SIZE);
    if(mb_handle != NULL)
    {  
        xTaskCreate(swirq_trig_task, "swirq_trig", 150, NULL, 1, NULL);
        
        if(xTaskCreate(msg_handler, "msg_handle", 150, NULL, 2, NULL) != pdTRUE)
        {
            printf("create task failed\n");
        }
        else
        {
            //启动调度器
            vTaskStartScheduler();
        }
    }
    else
    {
        printf("create msg buffer failed\n");
    }
    
    while(1)
    {
        ;
    }
		
	return 0;
}


