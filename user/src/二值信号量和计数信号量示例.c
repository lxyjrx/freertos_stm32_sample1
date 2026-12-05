#include <stdio.h>
#include <string.h>

#include "stm32f10x.h"

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"

//#define BINARY_SEMAPHORE
#define COUNTING_SEMAPHORE

#ifdef BINARY_SEMAPHORE
SemaphoreHandle_t xBinarySemaphore = NULL;
#elif defined(COUNTING_SEMAPHORE)
SemaphoreHandle_t xCountingSemaphore = NULL;
#endif

u32 ulIdleCycleCount = 0UL;
void vApplicationIdleHook( void )
{
    ulIdleCycleCount++;
}


// volatile 防止编译器优化，便于主循环/调试器观察
volatile u32 g_softIrqCount = 0;

// 函数名必须与启动文件向量表完全一致
void TIM6_IRQHandler(void)
{
    portBASE_TYPE HigherPriorityTaskWoken;
    HigherPriorityTaskWoken = pdFALSE;
    // 纯软中断没有外设标志位，NVIC 挂起位在进入 ISR 时由硬件自动清除，
    // 不需要也不能去清任何外设标志（如 TIM_ClearITPendingBit 没必要调用）
    
    // 软中断只做"短小精悍"的事：置标志、发信号量，耗时逻辑留给任务/主循环
    g_softIrqCount++;

#ifdef BINARY_SEMAPHORE
    xSemaphoreGiveFromISR(xBinarySemaphore, &HigherPriorityTaskWoken);
#elif defined(COUNTING_SEMAPHORE)
    xSemaphoreGiveFromISR(xCountingSemaphore, &HigherPriorityTaskWoken);
    xSemaphoreGiveFromISR(xCountingSemaphore, &HigherPriorityTaskWoken);
    xSemaphoreGiveFromISR(xCountingSemaphore, &HigherPriorityTaskWoken);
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

//每500毫秒产生一个软件中断来”模拟”中断事件
void vPeriodicTask( void *pvParameters ) 
{   
    //volatile int i = 0, j = 0;
    portTickType xLastWakeTime;
    xLastWakeTime = xTaskGetTickCount();
    portBASE_TYPE status;
    portTickType tick_to_wait = 100/portTICK_RATE_MS; 
    
    /* 和大多数任务一样，本任务也处于一个死循环中 */ 
    for( ;; ) 
    {
        printf("Periodic - About to generate an interrupt\n");
        SoftIRQ_Trigger();
        printf("Periodic - Interrupt generated\n");
        //延迟1000ms
        xTaskDelayUntil(&xLastWakeTime, 100 / portTICK_RATE_MS);   //周期任务，最坏执行时间:500MS
    } 
}

void vHandlerTask(void * pvParameters)
{
    u32 event_count = 0;
    for (;;)
    {
        #ifdef BINARY_SEMAPHORE
        xSemaphoreTake(xBinarySemaphore, portMAX_DELAY);
        #elif defined(COUNTING_SEMAPHORE)
        xSemaphoreTake(xCountingSemaphore, portMAX_DELAY);
        #endif
        event_count++;  //已处理的中断事件加1
        //处理中断事件
        printf("Handler - handling the %uth event, %u int triggered\n", event_count, g_softIrqCount);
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

#ifdef BINARY_SEMAPHORE
    xBinarySemaphore = xSemaphoreCreateBinary();    //数据是指针值
    if(xBinarySemaphore != NULL)
#elif defined(COUNTING_SEMAPHORE)
    xCountingSemaphore = xSemaphoreCreateCounting(10, 0);
    if(xCountingSemaphore != NULL)
#endif
    {
        #ifdef BINARY_SEMAPHORE
        printf("create binary semphore successfully\n");
        #elif defined(COUNTING_SEMAPHORE)        
        printf("create counting semaphore successfully\n");
        #endif
        
        //task init
        xTaskCreate( vHandlerTask,  "Handler",  150, NULL,  3, NULL );        
        xTaskCreate( vPeriodicTask, "Periodic", 150, NULL,  1, NULL );
    }
    else
    {
        #ifdef BINARY_SEMAPHORE
        printf("create binary semaphore failed!!!\n");
        #elif defined(COUNTING_SEMAPHORE)        
        printf("create counting semaphore failed\n");
        #endif
        
        for(;;);
    }
    
    //start kernel
    vTaskStartScheduler();
    
    while(1)
    {
        ;
    }
		
	return 0;
}


