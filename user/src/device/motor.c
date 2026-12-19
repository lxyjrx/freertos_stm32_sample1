#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "main.h"
#include "tim.h"

enum motor_state 
{
    MOTOR_STOP = 0,
    MOTOR_ACCEL,
    MOTOR_CONST,
    MOTOR_DECEL
};

enum motor_type
{
    FB_MOTOR = 0,
    ADF_MOTOR,
};

enum pwm_mode{
        SINGLE_PWMMODE = 0,
        CONTINUE_PWMMODE,
};

struct motor_param
{
    uint16_t cursteps;
    uint16_t accelsteps;
    uint16_t decelsteps;
    uint16_t conststeps;
    uint16_t totalsteps;
};

struct pwm_param
{
    uint16_t duty;
    uint16_t period;
};

struct stepmotor
{
    struct motor_param motor_config;    //参数配置
    struct pwm_param pwm_config;    //参数配置
    int8_t *name;
    uint8_t state;
    uint8_t type;    
    uint8_t jobmode;
    uint8_t pwmmode;
};

#define MOTOR_ACCEL_STEPS   10
#define MOTOR_DECEL_STEPS   10
#define MOTOR_CONST_STEPS   10
#define MOTOR_TOTAL_STEPS   (MOTOR_ACCEL_STEPS+MOTOR_CONST_STEPS+MOTOR_DECEL_STEPS)

static struct stepmotor *fbmotor = NULL;
static struct stepmotor *adfmotor = NULL;

static void fbmotor_config(void)
{
    fbmotor->state = MOTOR_STOP;
    fbmotor->type = FB_MOTOR;
    fbmotor->pwmmode = SINGLE_PWMMODE;
    fbmotor->pwm_config.duty = 5000;            //CCR
    fbmotor->pwm_config.period = (((fbmotor->pwm_config.duty)<<1)-1); //ARR
    fbmotor->motor_config.cursteps = 0;
    fbmotor->motor_config.accelsteps = 10;
    fbmotor->motor_config.decelsteps = 10;
    fbmotor->motor_config.conststeps = 10;
    fbmotor->motor_config.totalsteps = 30;    
    timer2_set_pwm_pulsewidth(CHANNEL2, fbmotor->pwm_config.duty);
}

void adfmotor_config(void)
{
    adfmotor->state = MOTOR_STOP;
    adfmotor->type = ADF_MOTOR;
    adfmotor->pwmmode = CONTINUE_PWMMODE;
    adfmotor->pwm_config.duty = 5000;            //CCR
    adfmotor->pwm_config.period = (((adfmotor->pwm_config.duty)<<1)-1); //ARR    
    adfmotor->motor_config.cursteps = 0;
    adfmotor->motor_config.accelsteps = 10;
    adfmotor->motor_config.decelsteps = 10;    
    timer2_set_pwm_pulsewidth(CHANNEL3, adfmotor->pwm_config.duty);
}

void motor_config(struct stepmotor *pmotor)
{
    if(NULL == pmotor)
    {
        printf("motor config invalid\n");
        return;
    }

    switch (pmotor->jobmode)
    {
        case FB_SCANMODE:
            fbmotor = pmotor;
            fbmotor_config();
            break;
        case ADF_SCANMODE:
            adfmotor = pmotor;
            adfmotor_config();
            break;
        default:
            printf("unknown motor config\n");
    }
}

static void motor_set_accelsteps(uint8_t type, uint16_t steps)
{
    if(type == FB_MOTOR)
    {
        fbmotor->motor_config.accelsteps = steps;
    }
    else
    {        
        adfmotor->motor_config.accelsteps = steps;
    }
}

uint16_t motor_get_accelsteps(uint8_t type)
{
    return (type == FB_MOTOR)?fbmotor->motor_config.accelsteps:adfmotor->motor_config.accelsteps;
}

static void motor_set_decelsteps(uint8_t type, uint16_t steps)
{
    if(type == FB_MOTOR)
    {
        fbmotor->motor_config.decelsteps = steps;
    }
    else
    {        
        adfmotor->motor_config.decelsteps = steps;
    }
}

uint16_t motor_get_decelsteps(uint8_t type)
{
    return (type == FB_MOTOR)?fbmotor->motor_config.decelsteps:adfmotor->motor_config.decelsteps;
}

void motor_set_totalsteps(uint8_t type, uint16_t steps)
{
    if(type == FB_MOTOR)
    {
        fbmotor->motor_config.totalsteps = steps;
    }
    else
    {        
        adfmotor->motor_config.totalsteps = steps;
    }
}

uint16_t motor_get_totalsteps(uint8_t type)
{
    return (type == FB_MOTOR)?(fbmotor->motor_config.totalsteps):(adfmotor->motor_config.totalsteps);
}

uint16_t motor_get_currentsteps(uint8_t type)
{
    return (type == FB_MOTOR)?(fbmotor->motor_config.cursteps):(adfmotor->motor_config.cursteps);
}

void motor_set_currentsteps(uint8_t type, uint16_t steps)
{
    if(type == FB_MOTOR)
    {
        fbmotor->motor_config.cursteps = steps;
    }
    else
    {        
        adfmotor->motor_config.cursteps = steps;
    }
}

uint16_t motor_conststage_last_step(void)
{
    return (fbmotor->motor_config.accelsteps) + (fbmotor->motor_config.conststeps);
}

void motor_set_state(uint8_t type, uint8_t state)
{
    if(type == FB_MOTOR)
    {
        fbmotor->state = state;
    }
    else
    {        
        adfmotor->state = state;
    }
}

uint8_t motor_get_state(uint8_t type)
{
    return (type == FB_MOTOR)?(fbmotor->state):(adfmotor->state);
}

void motor_step_inc(uint8_t type)
{
    if(type == FB_MOTOR)
    {
        fbmotor->motor_config.cursteps++;
    }
    else
    {        
        adfmotor->motor_config.cursteps++;
    }
}

void motor_start(uint8_t type)
{
    if(type == FB_MOTOR)
    {
        fbmotor->state = MOTOR_ACCEL;
    }
    else
    {
        adfmotor->state = MOTOR_ACCEL;
    }
}

void motor_stop(uint8_t type)
{   
    uint16_t totalsteps;

    if(type == FB_MOTOR)
    {
        totalsteps = motor_get_currentsteps(FB_MOTOR)+motor_get_decelsteps(FB_MOTOR);
        motor_set_totalsteps(FB_MOTOR, totalsteps);
        fbmotor->state = MOTOR_DECEL;
    }
    else
    {
        totalsteps = motor_get_currentsteps(ADF_MOTOR)+motor_get_decelsteps(ADF_MOTOR);
        motor_set_totalsteps(ADF_MOTOR, totalsteps);
        adfmotor->state = MOTOR_DECEL;
    }
}

