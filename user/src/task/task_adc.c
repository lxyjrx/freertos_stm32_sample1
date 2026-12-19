#include <stdio.h>

#include "main.h"
#include "device.h"

#define FLAG_START_ADC   0x01
#define FLAG_STOP_ADC    0x02

void adc_task(void *pvParameters)
{
    uint32_t value;
    
    for(;;)
    {        
        xTaskNotifyWaitIndexed(1, 0, FLAG_START_ADC|FLAG_STOP_ADC, &value, portMAX_DELAY);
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

