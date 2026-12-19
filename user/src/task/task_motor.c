#include <stdio.h>
#include <string.h>

#include "main.h"
#include "device.h"

#define START_MOTOR     0x01
#define STOP_MOTOR      0x02

void motor_task(void *pvParameters)
{
    uint32_t value;
    struct stepmotor fb_motor;
    struct stepmotor adf_motor;
    memset((void *)&fb_motor, 0x00, sizeof(struct stepmotor));
    memset((void *)&adf_motor, 0x00, sizeof(struct stepmotor));
    for(;;)
    {                
        xTaskNotifyWaitIndexed(1, 0, START_MOTOR|STOP_MOTOR, &value, portMAX_DELAY);
        printf("6666666666\n");
        if ((value & START_MOTOR) != 0)
        {   
            fb_motor.jobmode = FB_SCANMODE;
            fb_motor.name = (int8_t *)"fb motor";
            motor_config(&fb_motor);

            adf_motor.jobmode = ADF_SCANMODE;
            adf_motor.name = (int8_t *)"adf motor";
            motor_config(&adf_motor);
            
            //motor_start(FB_MOTOR);
            motor_start(ADF_MOTOR);
            TimerStart(TIMER2);

            printf("收到motor启动命令\n");
        }
        if ((value & STOP_MOTOR) != 0)
        {
            //motor_stop(FB_MOTOR);
            motor_stop(ADF_MOTOR);
            printf("收到motor暂停命令\n");
        }
    }
}

