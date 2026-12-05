#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "stm32f10x.h"

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"

/* 声明xQueueHandle变量。这个变量将会用于打印任务和中断往守护任务发送消息。 */
xQueueHandle print_queue;
xTaskHandle task1_handle;

/* 定义任务和中断将会通过守护任务输出的字符串。 */
static const char *strings_to_print[] = 
{
    "Task 1 ***************\n",
    "Task 2 ---------------\n",
    "tick hook#############\n"
};

//心跳钩子，用于每200ticks发送消息到守护任务
void vApplicationTickHook( void )
{
    static portBASE_TYPE count = 0;
    portBASE_TYPE xHigherPriorityTaskWoken = pdFALSE;

    count++;
    if(count >= 200)
    {
        //将打印信息写入队首
        xQueueSendToFrontFromISR(print_queue, &strings_to_print[2], &xHigherPriorityTaskWoken);

        count = 0;
    }
}

void vApplicationStackOverflowHook( TaskHandle_t xTask, char * pcTaskName )
{
    printf("[%s]stack overflow happened!!!\n", pcTaskName);
    vTaskSuspendAll();
}

//终端输出的守护任务
static void print_gatekeeper_task(void *pvParameters)
{
    char *messg;

    /* 这是唯一允许直接访问终端输出的任务。任何其它任务想要输出字符串，都不能直接访问终端，而是将要
        输出的字符串发送到此任务。并且因为只有本任务才可以访问标准输出，所以本任务在实现上不需要考虑互斥
        和串行化等问题。 */
    for( ;; )
    {
        /* 等待信息到达。指定了一个无限长阻塞超时时间，所以不需要检查返回值 – 此函数只会在成功收到
            消息时才会返回。 */
        xQueueReceive(print_queue, &messg, portMAX_DELAY);
        /* 输出收到的字符串。 */
        printf("%s\n", messg);
    }
}

//定义局部大数组，模拟栈溢出场景
void stack_overflow_test(void)
{
    volatile char buffer[601] = {[0 ... 600]=0x33};
    for(volatile int i=0; i<2; i++)
    {
        buffer[i] = 0x36;
    }
}

//打印信息任务，阻塞随机时间然后发送打印信息到守护任务
static void print_task(void * pvParameters)
{
    unsigned portBASE_TYPE index;
    index = (unsigned portBASE_TYPE)pvParameters;
     
    for (;;)
    {
        stack_overflow_test();
        /* 打印输出字符串，不能直接输出，通过队列将字符串指针发送到守护任务。队列在调度器启动之前就
            创建了，所以任务执行时队列就已经存在了。并没有指定超时等待时间，因为队列空间总是有效。 */
        xQueueSendToBack(print_queue, &strings_to_print[index], 0);
        //printf("free stack:%ld\n", uxTaskGetStackHighWaterMark(NULL));
        vTaskDelay((rand() & 0x7f));        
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
    
    /* 创建队列，深度为5，数据单元类型为字符指针。 */
    print_queue = xQueueCreate(5, sizeof(char *));
    if(print_queue != NULL)
    {
        /* 本例中的任务会使用一个随机延迟时间，这里给随机数发生器生成种子。 */
        srand(567);

        /* 创建任务的两个实例，用于向守护任务发送信息。任务入口参数传入需要输出的字符串索引号。这两
            个任务具有不同的优先级，所以高优先级任务有时会抢占低优先级任务。 */
        xTaskCreate(print_task, "print1", 150, (void *)0, 1, &task1_handle);
        xTaskCreate(print_task, "print2", 150, (void *)1, 2, NULL );

        /* 创建守护任务。这是唯一一个允许直接访问标准输出的任务。 */
        xTaskCreate(print_gatekeeper_task, "gatekeeper", 150, NULL, 0, NULL);

        //启动调度器
        vTaskStartScheduler();
    }
    
    while(1)
    {
        ;
    }
		
	return 0;
}


