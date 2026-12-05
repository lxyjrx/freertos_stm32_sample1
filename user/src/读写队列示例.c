#include <stdio.h>
#include <string.h>

#include "stm32f10x.h"

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"

u32 ulIdleCycleCount = 0UL;
void vApplicationIdleHook( void )
{
    ulIdleCycleCount++;
}


TaskHandle_t sender1_task_handle;
TaskHandle_t sender2_task_handle;
TaskHandle_t receiver_task_handle;
QueueHandle_t xqueue;

/* 定义队列传递的结构类型。 */
typedef struct
{
    unsigned char ucValue;
    char *ucSource;
} xData;

/* 声明两个xData类型的变量，通过队列进行传递。 */
static const xData xStructsToSend[ 2 ] =
{
    { 100, "sender1" }, /* Used by Sender1. */
    { 200, "sender2" } /* Used by Sender2. */
};


void receiver_task(void * pvParameters)
{
    portBASE_TYPE status;
    void *msg;
    
    for (;;)
    {
        printf("rece runs\n");
        if(uxQueueMessagesWaiting(xqueue) != 3)
        {
            printf("queue is not full");
        }
        
        status = xQueueReceive(xqueue, (void *)&msg, 0);
        if(status != pdPASS)
        {
            printf("receive data failed\n");
        }
        else
        {
            if(strncmp(((xData *)msg)->ucSource, "sender1", strlen("sender1")) == 0)
            {
                printf("from sender1:%hhu\n", ((xData *)msg)->ucValue);
            }
            else if(strncmp(((xData *)msg)->ucSource, "sender2", strlen("sender2")) == 0)
            {
                printf("from sender2:%hhu\n", ((xData *)msg)->ucValue);
            }
        }  
    }
}

void sender_task( void *pvParameters ) 
{   
    //volatile int i = 0, j = 0;
    //portTickType xLastWakeTime;
    //xLastWakeTime = xTaskGetTickCount();
    portBASE_TYPE status;
    portTickType tick_to_wait = 100/portTICK_RATE_MS; 
    
    /* 和大多数任务一样，本任务也处于一个死循环中 */ 
    for( ;; ) 
    {
        if(strncmp(((xData *)pvParameters)->ucSource, "sender1", strlen("sender1")) == 0)
        {
            printf("sender1 runs\n");
        }
        else if(strncmp(((xData *)pvParameters)->ucSource, "sender2", strlen("sender2")) == 0)
        {
            printf("sender2 runs\n");
        }
        //uint16_t pwm_period;
        //temp ^= 0x01;
        status = xQueueSendToBack(xqueue, &pvParameters, tick_to_wait);
        if(status != pdPASS)
        {
            printf("send to queue failed\n");
            //vTaskDelete(NULL);
        }
        
        taskYIELD();    //让其他写任务得到执行
        //延迟1000ms
        //xTaskDelayUntil(&xLastWakeTime, 10 / portTICK_RATE_MS);   //周期任务，最坏执行时间:1s
        //vTaskDelay(1000 / portTICK_RATE_MS);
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
    SoftIRQ_Init();

    
    xqueue = xQueueCreate(3, 8);    //数据是指针值
    if(xqueue != NULL)
    {
        printf("create queue successfully\n");

        //task init
        xTaskCreate( sender_task, "sender2_task", 150, ( void * ) &xStructsToSend[1],  2, &sender2_task_handle );        
        xTaskCreate( sender_task, "sender1_task", 150, ( void * ) &xStructsToSend[0],  2, &sender1_task_handle );
        xTaskCreate(receiver_task, "rece_task", 150, NULL, 1, &receiver_task_handle);
    }
    else
    {
        printf("create queue failed!!!\n");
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


