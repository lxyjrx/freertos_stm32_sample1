#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "stm32f10x.h"

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
#include "message_buffer.h"

xTaskHandle handler;

//测试时4选1
#define BINARY_SEM_TEST     0
#define COUNTING_SEM_TEST   0
#define EVENTGROUP_TEST     0
#define MAILBOX_TEST        1

#if EVENTGROUP_TEST
#define TX_BIT  0x01
#define RX_BIT  0x02
#endif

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

    #if BINARY_SEM_TEST
    //vTaskNotifyGiveFromISR(handler, &HigherPriorityTaskWoken);    //通知值索引0
    //xTaskNotifyFromISR(handler, 0, eIncrement, &HigherPriorityTaskWoken);//通知值索引0    
    xTaskNotifyIndexedFromISR(handler, 0, 0, eIncrement, &HigherPriorityTaskWoken);//通知值索引0    
    #elif COUNTING_SEM_TEST
    xTaskNotifyIndexedFromISR(handler, 0, 0, eIncrement, &HigherPriorityTaskWoken);//通知值索引0    
    xTaskNotifyIndexedFromISR(handler, 0, 0, eIncrement, &HigherPriorityTaskWoken);//通知值索引0    
    #elif EVENTGROUP_TEST
    xTaskNotifyFromISR(handler, TX_BIT, eSetBits, &HigherPriorityTaskWoken);    
    #elif MAILBOX_TEST
    xTaskNotifyFromISR(handler, 0x1234, eSetValueWithOverwrite, &HigherPriorityTaskWoken);
    #endif
    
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
        SoftIRQ_Trigger();
        
        xTaskDelayUntil(&xLastWakeTime, ticks_to_wait); //周期执行
    }
}

//负责发送通知的任务
static void sender_task(void *pvParameters)
{    
    portTickType xLastWakeTime = xTaskGetTickCount();    
    TickType_t ticks_to_wait = pdMS_TO_TICKS(500);  //500ms
    
    for( ;; )
    {
    #if COUNTING_SEM_TEST           
        xTaskNotifyGiveIndexed(handler, 0); //只能当作信号量使用
    #elif EVENTGROUP_TEST
        xTaskNotify(handler, RX_BIT, eSetBits);
    #elif MAILBOX_TEST
        xTaskNotify(handler, 0x5678, eSetValueWithOverwrite);
    #endif

        xTaskDelayUntil(&xLastWakeTime, ticks_to_wait);
    }
}

//处理消息的任务
static void handler_task(void * pvParameters)
{    
    portTickType xLastWakeTime = xTaskGetTickCount();
    TickType_t ticks_to_wait = portMAX_DELAY;   //pdMS_TO_TICKS(200);  //200ms
    uint32_t value;
    
    for (;;)
    {
    #if BINARY_SEM_TEST
        //ulTaskNotifyTake(pdTRUE, ticks_to_wait);
        //xTaskNotifyWait(0, 0xffffffff, &value, portMAX_DELAY);
        xTaskNotifyWaitIndexed(0, 0, 0xffffffff, &value, ticks_to_wait);        
        printf("handle the event, notify value:%u\n", value);
        
    #elif COUNTING_SEM_TEST
        //第一次返回3，代表还有两个事件待处理
        value = ulTaskNotifyTakeIndexed(0, pdFALSE, ticks_to_wait);//通知值索引0            
        printf("handle the event, notify value:%u\n", value);
        
    #elif EVENTGROUP_TEST
    xTaskNotifyWaitIndexed(0, 0, TX_BIT|RX_BIT, &value, ticks_to_wait);    
    printf("notify value:%#x\n", value);

    if ((value & TX_BIT) != 0)
    {
        //TX完成处理流程
        printf("handle the TX event\n");
    }
    if ((value & RX_BIT) != 0)
    {
        //RX完成处理流程
        printf("handle the RX event\n");
    }
    
    #elif MAILBOX_TEST
    xTaskNotifyWaitIndexed(0, 0, 0xffffffff, &value, ticks_to_wait);
    printf("handle the msg: %#x\n", value);

    #endif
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

    xTaskCreate(swirq_trig_task, "swirq_trig", 150, NULL, 1, NULL);
    xTaskCreate(sender_task, "sender", 150, NULL, 1, NULL);
    xTaskCreate(handler_task, "handler", 150, NULL, 2, &handler);

    //启动调度器
    vTaskStartScheduler();
    
    while(1)
    {
        ;
    }
		
	return 0;
}


