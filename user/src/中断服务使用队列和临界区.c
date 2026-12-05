#include <stdio.h>
#include <string.h>

#include "stm32f10x.h"

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"

u32 ulIdleCycleCount = 0UL;
void vApplicationIdleHook( void )
{
    ulIdleCycleCount++;
}


// volatile 防止编译器优化，便于主循环/调试器观察
volatile u32 g_softIrqCount = 0;

//队列句柄
xQueueHandle integer_queue;
xQueueHandle string_queue;

// 函数名必须与启动文件向量表完全一致
void TIM6_IRQHandler(void)
{
    // 纯软中断没有外设标志位，NVIC 挂起位在进入 ISR 时由硬件自动清除，
    // 不需要也不能去清任何外设标志（如 TIM_ClearITPendingBit 没必要调用）    
    // 软中断只做"短小精悍"的事：置标志、发信号量，耗时逻辑留给任务/主循环
    portBASE_TYPE HigherPriorityTaskWoken = pdFALSE;
    unsigned portLONG receive_buffer;
    const char *strings[] = 
    {
        "String 0\n",
        "String 1\n",
        "String 2\n",
        "String 3\n"
    };
    
    g_softIrqCount++;   //中断计数

    /* 循环读取队列数据直到队列为空 */
    while(xQueueReceiveFromISR(integer_queue, &receive_buffer, &HigherPriorityTaskWoken) != errQUEUE_EMPTY)
    {
        /* 截断收到的数据，保留低两位(数值范围0到3),然后将索引到的字符串指针发送到另一个队列 */
        receive_buffer &= 0x03;
        xQueueSendToBackFromISR(string_queue, &strings[receive_buffer], &HigherPriorityTaskWoken);
    }
    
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

//每200毫秒往队列中发送五个数值，五个数值都发送完后就产生一个软件中断。
void integer_generator( void *pvParameters ) 
{   
    portTickType xLastWakeTime;
    xLastWakeTime = xTaskGetTickCount();
    portTickType ticks_to_wait = 200 / portTICK_RATE_MS;
    unsigned portLONG value_to_send = 0;
    unsigned portLONG i = 0;
    
    /* 和大多数任务一样，本任务也处于一个死循环中 */ 
    for( ;; ) 
    {
        for(i=0; i<5; i++)
        {
            xQueueSendToBack(integer_queue, &value_to_send, 0);
            value_to_send++;
        }
        
        printf("Periodic - about to generate an interrupt\n");
        SoftIRQ_Trigger();
        printf("Periodic - interrupt generated\n");
        
        xTaskDelayUntil(&xLastWakeTime, ticks_to_wait);   //周期任务，最坏执行时间:500MS
    }
}

void string_printer(void * pvParameters)
{
    unsigned portLONG value_to_send = 0;
    char *buffer = NULL;
    
    for (;;)
    {
        xQueueReceive(string_queue, &buffer, portMAX_DELAY);
        //挂起调度器进入临界区
        vTaskSuspendAll();
        printf("string_printer - %s\n", buffer);
        //恢复调度器退出临界区
        xTaskResumeAll();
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

    integer_queue = xQueueCreate(10, sizeof(u32));
    string_queue  = xQueueCreate(10, sizeof(char *));

    //task init
    /* 创建任务用于往中断服务例程中发送数值。此任务优先级为1 */
    xTaskCreate( integer_generator, "IntGen", 150, NULL, 1, NULL );
    /* 创建任务用于从中断服务例程中接收字符串，并打印输出。此任务优先级为2 */
    xTaskCreate( string_printer, "String", 150, NULL, 2, NULL );
    
    //start kernel
    vTaskStartScheduler();
    
    while(1)
    {
        ;
    }
		
	return 0;
}


