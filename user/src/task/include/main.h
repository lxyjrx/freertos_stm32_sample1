#ifndef MAIN_H
#define MAIN_H

#include "FreeRTOS.h"
#include "semphr.h"
#include "task.h"
#include "stream_buffer.h"

extern SemaphoreHandle_t g_xBinarySemaphore;
extern StreamBufferHandle_t g_sb;

extern xTaskHandle g_adc_task_handle;
extern xTaskHandle g_motor_task_handle;

enum job_mode
{
    FB_SCANMODE = 0,
    ADF_SCANMODE,
};
    
#endif
