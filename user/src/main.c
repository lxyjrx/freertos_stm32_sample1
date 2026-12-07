#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "stm32f10x.h"

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
#include "event_groups.h"


#define BIT_DATA_READY    (1 << 0)
#define BIT_TX_DONE       (1 << 1)
#define BIT_DEVICE_READY  (1 << 2)

#define BIT_SENSOR1_READY  (1 << 3)
#define BIT_SENSOR2_READY  (1 << 4)
#define BIT_SENSOR3_READY  (1 << 5)


EventGroupHandle_t s_eventgroup_handle;

xTaskHandle s_handler;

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

    /* 把置位操作交给 FreeRTOS 守护任务，也就是定时器服务任务执行 */
    xEventGroupSetBitsFromISR(s_eventgroup_handle, BIT_DEVICE_READY, &HigherPriorityTaskWoken);
    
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
        printf("device ready about to trigger\n");
        SoftIRQ_Trigger();
        
        xTaskDelayUntil(&xLastWakeTime, ticks_to_wait); //周期执行
    }
}

//负责置位事件位的任务
static void sensor1_task(void *pvParameters)
{    
    portTickType xLastWakeTime = xTaskGetTickCount();    
    TickType_t ticks_to_wait = pdMS_TO_TICKS(500);  //500ms
    
    for( ;; )
    {
        printf("sensor1 job finished\n");
        xEventGroupSetBits(s_eventgroup_handle, BIT_SENSOR1_READY);
        
        xTaskDelayUntil(&xLastWakeTime, ticks_to_wait);
    }
}

//负责置位事件位的任务
static void sensor2_task(void *pvParameters)
{    
    portTickType xLastWakeTime = xTaskGetTickCount();    
    TickType_t ticks_to_wait = pdMS_TO_TICKS(500);  //500ms
    
    for( ;; )
    {
        printf("sensor2 job finished\n");
        xEventGroupSetBits(s_eventgroup_handle, BIT_SENSOR2_READY);
        
        xTaskDelayUntil(&xLastWakeTime, ticks_to_wait);
    }
}

//负责置位事件位的任务
static void sensor3_task(void *pvParameters)
{    
    portTickType xLastWakeTime = xTaskGetTickCount();    
    TickType_t ticks_to_wait = pdMS_TO_TICKS(500);  //500ms
    
    for( ;; )
    {
        printf("sensor3 job finished\n");
        xEventGroupSetBits(s_eventgroup_handle, BIT_SENSOR3_READY);
        
        xTaskDelayUntil(&xLastWakeTime, ticks_to_wait);
    }
}

//多事件同步任务
static void s_handler_task(void * pvParameters)
{    
    portTickType xLastWakeTime = xTaskGetTickCount();
    TickType_t ticks_to_wait = pdMS_TO_TICKS(600);  //1000ms
    EventBits_t uxBits;
    
    for (;;)
    {
        /* 多任务完成后，统一触发后续处理 */
        uxBits = xEventGroupWaitBits(s_eventgroup_handle, 
                                     BIT_SENSOR1_READY|BIT_SENSOR2_READY|BIT_SENSOR3_READY|BIT_DEVICE_READY,
                                     pdTRUE, pdTRUE, ticks_to_wait);

        if((uxBits & (BIT_SENSOR1_READY|BIT_SENSOR2_READY|BIT_SENSOR3_READY|BIT_DEVICE_READY))
            == (BIT_SENSOR1_READY|BIT_SENSOR2_READY|BIT_SENSOR3_READY|BIT_DEVICE_READY))
        {            
            printf("all job finished, next to do something\n");
        }
        else
        {
            printf("time out due to Some job hasn't been finished!!!\n");
        }
    }
}

int main(void)
{
    //设置NVIC中断优先级分组为组4
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_4);
    int a = 1;
    printf("a = %d\n", a);
    //UART_Init();
    //OS init
    //......
    //printf("1234567890\n");
    SoftIRQ_Init(); //初始化软中断

    //创建一个事件组
    s_eventgroup_handle = xEventGroupCreate();
    if(s_eventgroup_handle != NULL)
    {
        xTaskCreate(swirq_trig_task, "swirq_trig", 150, NULL, 1, NULL);
        
        xTaskCreate(sensor1_task, "sensor1", 150, NULL, 1, NULL);
        xTaskCreate(sensor2_task, "sensor2", 150, NULL, 1, NULL);        
        xTaskCreate(sensor3_task, "sensor3", 150, NULL, 1, NULL);
        
        xTaskCreate(s_handler_task, "s_handler", 150, NULL, 2, &s_handler);

        //启动调度器
        vTaskStartScheduler();
    }

    while(1)
    {
        ;
    }
		
	return 0;
}


