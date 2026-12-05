#include <stdio.h>
#include <string.h>
#include <stdlib.h>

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

xSemaphoreHandle mutex;

void string_printer(void * pvParameters)
{
    unsigned portLONG value_to_send = 0;
    char *buffer = (char *)pvParameters;
    
    for (;;)
    {
        //申请互斥量
        xSemaphoreTake(mutex, portMAX_DELAY);
        printf("%s\n", buffer);
        //释放互斥量
        xSemaphoreGive(mutex);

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
    
    //创建一个互斥量
    mutex = xSemaphoreCreateMutex();
    if(mutex != NULL)
    {
        /* 本例中的任务会使用一个随机延迟时间，这里给随机数发生器生成种子。 */
        srand(567);
        
        xTaskCreate(string_printer, "print1", 150, "Task 1 ******\n", 1, NULL);
        xTaskCreate(string_printer, "print2", 150, "Task 2 ======\n", 2, NULL );
    }
    
    //start kernel
    vTaskStartScheduler();
    
    while(1)
    {
        ;
    }
		
	return 0;
}


