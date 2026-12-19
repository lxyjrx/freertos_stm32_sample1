#include <stdio.h>

#include"stm32f10x.h"
#include "stm32f10x_rcc.h"
#include "stm32f10x_gpio.h"
#include "stm32f10x_tim.h"

#include "main.h"
#include "motor.h"

#define PWM_INPUT_MODE  0
#define INPUT_CAP_MODE  1

enum {
        TIMER2 = 2,
        TIMER3,
        TIMER4
};

enum timer_channel{
        CHANNEL1 = 1,
        CHANNEL2,
        CHANNEL3,
        CHANNEL4
};

static uint16_t s_timer2_duty2 = 0;
static uint16_t s_timer2_duty3 = 0;

static uint8_t s_pwm_mode;

//==========================TIMER模块对外提供的接口=======================//
static void TIME2_Init(uint16_t arr,uint16_t psc)//arr为自动装载值，psc为预分频系数
{
	TIM_TimeBaseInitTypeDef TIM_TimeBaseInitTypeStruct;
    TIM_OCInitTypeDef TIM_OCInitStruct;
    GPIO_InitTypeDef GPIO_InitStruct;
	NVIC_InitTypeDef NVIC_InitTypeStruct;
	
    
	RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2,ENABLE);//时钟使能
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA,ENABLE);//使能GPIOA、复用功能时钟
	
    //PA1引脚GPIO初始化,用于输出pwm
    GPIO_InitStruct.GPIO_Pin = GPIO_Pin_1;
    GPIO_InitStruct.GPIO_Mode = GPIO_Mode_AF_PP;
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(GPIOA, &GPIO_InitStruct);
    
    //PA2引脚GPIO初始化，用于输出pwm
    GPIO_InitStruct.GPIO_Pin = GPIO_Pin_2;
    GPIO_InitStruct.GPIO_Mode = GPIO_Mode_AF_PP;
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(GPIOA, &GPIO_InitStruct);
    
	//定时器初始化
	TIM_TimeBaseInitTypeStruct.TIM_ClockDivision = TIM_CKD_DIV1;
	TIM_TimeBaseInitTypeStruct.TIM_CounterMode = TIM_CounterMode_Up;//计数方式
	TIM_TimeBaseInitTypeStruct.TIM_Period = arr;//自动装载值
	TIM_TimeBaseInitTypeStruct.TIM_Prescaler = psc;//预分频系数
	TIM_TimeBaseInit(TIM2, &TIM_TimeBaseInitTypeStruct);

    //channel2 初始化输出比较参数
    //TIM_OCInitStruct.TIM_OCMode = TIM_OCMode_PWM1;  //CNT < CCR：输出有效电平
    //TIM_OCInitStruct.TIM_OutputState = TIM_OutputState_Enable;
    //TIM_OCInitStruct.TIM_OCPolarity = TIM_OCPolarity_High;  //输出极性高电平有效
    //TIM_OCInitStruct.TIM_Pulse = s_timer2_duty2; //脉宽，计时500ms后翻转一次
    //TIM_OC2Init(TIM2, &TIM_OCInitStruct);

    //channel3 初始化输出比较参数
    TIM_OCInitStruct.TIM_OCMode = TIM_OCMode_PWM1;  //CNT < CCR：输出无效电平
    TIM_OCInitStruct.TIM_OutputState = TIM_OutputState_Enable;
    TIM_OCInitStruct.TIM_OCPolarity = TIM_OCPolarity_High;  //输出极性高电平有效
    TIM_OCInitStruct.TIM_Pulse = s_timer2_duty3; //脉宽，计时500ms后翻转一次
    TIM_OC3Init(TIM2, &TIM_OCInitStruct);
    
    //TIM_ARRPreloadConfig(TIM2, ENABLE);
    //TIM_OC2PreloadConfig(TIM2, TIM_OCPreload_Enable);
    TIM_OC3PreloadConfig(TIM2, TIM_OCPreload_Enable);

    //清除定时器更新标志
    TIM_ClearITPendingBit(TIM2,TIM_IT_Update|TIM_IT_CC2|TIM_IT_CC3);
    //TIM_CtrlPWMOutputs(TIM2, ENABLE);
    
    //使能更新事件触发trigger output
    //TIM_SelectOutputTrigger(TIM2, TIM_TRGOSource_OC2Ref);
    //使能定时器的中断
	TIM_ITConfig(TIM2, TIM_IT_Update|TIM_IT_CC2|TIM_IT_CC3, ENABLE);
    
	//使能NVIC irq通道
	NVIC_InitTypeStruct.NVIC_IRQChannel = TIM2_IRQn;    //中断通道
	NVIC_InitTypeStruct.NVIC_IRQChannelCmd = ENABLE;
	NVIC_InitTypeStruct.NVIC_IRQChannelPreemptionPriority = 5;
	NVIC_InitTypeStruct.NVIC_IRQChannelSubPriority = 0;
	NVIC_Init(&NVIC_InitTypeStruct);
}

static void TIME3_Init(uint16_t arr,uint16_t psc)//arr为自动装载值，psc为预分频系数
{
	TIM_TimeBaseInitTypeDef TIM_TimeBaseInitTypeStruct;
    GPIO_InitTypeDef GPIO_InitStruct;
    TIM_ICInitTypeDef TIM_ICInitStruct;
	NVIC_InitTypeDef NVIC_InitTypeStruct;
	
	RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM3,ENABLE);//时钟使能
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA,ENABLE);//使能GPIOA时钟

    //PA6引脚GPIO初始化,用于捕获输入的pwm信号,测量其周期
    GPIO_InitStruct.GPIO_Pin = GPIO_Pin_6;
    GPIO_InitStruct.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(GPIOA, &GPIO_InitStruct);
    
	//定时器初始化
	TIM_ARRPreloadConfig(TIM3, ENABLE);
	TIM_TimeBaseInitTypeStruct.TIM_ClockDivision = TIM_CKD_DIV4;    //采样频率基准fDTS = 16MHz
	TIM_TimeBaseInitTypeStruct.TIM_CounterMode = TIM_CounterMode_Up;//计数方式
	TIM_TimeBaseInitTypeStruct.TIM_Period = arr;//自动装载值
	TIM_TimeBaseInitTypeStruct.TIM_Prescaler = psc;//预分频系数
	TIM_TimeBaseInit(TIM3, &TIM_TimeBaseInitTypeStruct);
    
    //清除定时器更新标志
    TIM_ClearITPendingBit(TIM3,TIM_IT_Update);

#if INPUT_CAP_MODE
    //channel1 设置捕获参数
    TIM_ICInitStruct.TIM_Channel = TIM_Channel_1;   //IC1
    TIM_ICInitStruct.TIM_ICFilter = 0xf;    //实际采样频率设为500KHz,连续采8次，可以滤掉16微秒的干扰
    TIM_ICInitStruct.TIM_ICPolarity = TIM_ICPolarity_Rising;  //捕获极性
    TIM_ICInitStruct.TIM_ICPrescaler = TIM_ICPSC_DIV1; //每检测到一个有效边沿就捕获一次
    TIM_ICInitStruct.TIM_ICSelection = TIM_ICSelection_DirectTI;
    TIM_ICInit(TIM3, &TIM_ICInitStruct);
	TIM_ITConfig(TIM3, TIM_IT_Update | TIM_IT_CC1, ENABLE);

#elif PWM_INPUT_MODE
    //channel1 设置捕获参数
    TIM_ICInitStruct.TIM_Channel = TIM_Channel_1;   //IC1
    TIM_ICInitStruct.TIM_ICFilter = 0xf;    //采样频率设为500KHz,连续采8次，可以滤掉16微秒的干扰
    TIM_ICInitStruct.TIM_ICPolarity = TIM_ICPolarity_Rising;  //捕获极性
    TIM_ICInitStruct.TIM_ICPrescaler = TIM_ICPSC_DIV1; //每检测到一个有效边沿就捕获一次
    TIM_ICInitStruct.TIM_ICSelection = TIM_ICSelection_DirectTI; 
    TIM_PWMIConfig(TIM3, &TIM_ICInitStruct);

    //channel2 设置捕获参数
    TIM_ICInitStruct.TIM_Channel = TIM_Channel_2;   //IC2
    TIM_ICInitStruct.TIM_ICFilter = 0xf;    //采样频率设为500KHz,连续采8次，可以滤掉16微秒的干扰
    TIM_ICInitStruct.TIM_ICPolarity = TIM_ICPolarity_Falling;  //捕获极性
    TIM_ICInitStruct.TIM_ICPrescaler = TIM_ICPSC_DIV1; //每检测到一个有效边沿就捕获一次
    TIM_ICInitStruct.TIM_ICSelection = TIM_ICSelection_IndirectTI; //捕获TI1
    TIM_PWMIConfig(TIM3, &TIM_ICInitStruct);
    //TIM_SelectInputTrigger(TIM3, TIM_TS_TI1FP1);  //选择触发源
    //TIM_SelectSlaveMode(TIM3, TIM_SlaveMode_Reset);
    //TIM_SelectMasterSlaveMode(TIM3, TIM_MasterSlaveMode_Disable);
    
	TIM_ITConfig(TIM3, TIM_IT_Update | TIM_IT_CC1 | TIM_IT_CC2, ENABLE);
#endif
	//使能定时器的中断,  包括更新中断、CC1捕获中断
	
	//中断优先级分组
	NVIC_InitTypeStruct.NVIC_IRQChannel = TIM3_IRQn;//中断通道 
	NVIC_InitTypeStruct.NVIC_IRQChannelCmd = ENABLE;
	NVIC_InitTypeStruct.NVIC_IRQChannelPreemptionPriority = 5;
	NVIC_InitTypeStruct.NVIC_IRQChannelSubPriority = 0;
	NVIC_Init(&NVIC_InitTypeStruct);
}

int TimerStart(uint8_t timer_to_start)
{
    if(timer_to_start < 2 || timer_to_start > 4)
    {
        printf("no this timer, start failed!!!\n");
        return -1;
    }

    switch (timer_to_start)
    {
        case TIMER2:
            TIM_Cmd(TIM2,ENABLE);
            break;
        case TIMER3:
            TIM_Cmd(TIM3,ENABLE);
            break;
        case TIMER4:
            TIM_Cmd(TIM4,ENABLE);
            break;
        default:
            break;
    }

    return 0;
}

int TimerStop(uint8_t timer_to_stop)
{
    if(timer_to_stop < 2 || timer_to_stop > 4)
    {
        printf("no this timer, stop failed!!!\n");
        return -1;
    }

    switch (timer_to_stop)
    {
        case TIMER2: 
            TIM_Cmd(TIM2,DISABLE);
            break;
        case TIMER3:
            TIM_Cmd(TIM3,DISABLE);
            break;
        case TIMER4:
            TIM_Cmd(TIM4,DISABLE);
            break;
        default:
            break;
    }

    return 0;
}

void timer2_set_pwm_pulsewidth(uint8_t channel, uint16_t value)
{
    if(channel < CHANNEL1 || channel > CHANNEL4)
    {
        printf("invalid timer channel\n");
        return;
    }
    
    switch (channel)
    {
        case CHANNEL2:
            s_timer2_duty2 = value;
            TIM_SetCompare2(TIM2, s_timer2_duty2);    //pwm占空比设置为50%    
            break;
        case CHANNEL3:
            s_timer2_duty3 = value;
            TIM_SetCompare3(TIM2, s_timer2_duty3);    //pwm占空比设置为50%  
            break;
        default:
            printf("unknown\n");
    }
}

static inline void timer2_change_pulsewidth2(int16_t width)
{
    s_timer2_duty2 += width;
    TIM_SetCompare2(TIM2, s_timer2_duty2);    //pwm占空比设置为50%    
}

static inline void timer2_change_pulsewidth3(int16_t width)
{
    s_timer2_duty3 += width;
    TIM_SetCompare3(TIM2, s_timer2_duty3);    //pwm占空比设置为50%    
}

void TimerInit(void)
{
    //设置一个定时器，输出pwm信号
    TIME2_Init(9999, 6399);

    //设置定时器，输入捕获pwm信号
    //TIME3_Init(9999, 6399);
}

void TIM2_IRQHandler(void)
{
    //判断是否为定时器2产生的更新中断
	if(TIM_GetITStatus(TIM2,TIM_IT_Update) != RESET)
	{
        TIM_ClearITPendingBit(TIM2,TIM_IT_Update); 
       
        if(motor_get_state(FB_MOTOR) != MOTOR_STOP)
        {
            TIM_SetAutoreload(TIM2, (s_timer2_duty2<<1));
        }

        if((motor_get_state(ADF_MOTOR) == MOTOR_ACCEL)||(motor_get_state(ADF_MOTOR) == MOTOR_DECEL))
        {
            TIM_SetAutoreload(TIM2, (s_timer2_duty3<<1));
        }
	}
    
    if(TIM_GetITStatus(TIM2,TIM_IT_CC2) != RESET)   //
	{
		//要手动的清理中断标志位
		TIM_ClearITPendingBit(TIM2,TIM_IT_CC2);

        if(motor_get_state(FB_MOTOR) != MOTOR_STOP)
        {
            motor_step_inc(FB_MOTOR);
        }
        
        if((motor_get_state(FB_MOTOR) == MOTOR_ACCEL)
            && (motor_get_currentsteps(FB_MOTOR) < motor_get_accelsteps(FB_MOTOR)))
        {
            timer2_change_pulsewidth2(-400);
        }
        else if((motor_get_state(FB_MOTOR) == MOTOR_CONST)
        && (motor_get_currentsteps(FB_MOTOR) == motor_conststage_last_step()))
        {
            timer2_change_pulsewidth2(400);
        }
        else if((motor_get_state(FB_MOTOR) == MOTOR_DECEL)
            && (motor_get_currentsteps(FB_MOTOR) < motor_get_totalsteps(FB_MOTOR)))
        {
            timer2_change_pulsewidth2(400);      
        }
        
        /* motor状态机切换 */   
        if(motor_get_currentsteps(FB_MOTOR) == motor_get_accelsteps(FB_MOTOR))
        {
            motor_set_state(FB_MOTOR, MOTOR_CONST);
        }
        else if(motor_get_currentsteps(FB_MOTOR) == motor_conststage_last_step())
        {
            motor_set_state(FB_MOTOR, MOTOR_DECEL);
        }
        else if(motor_get_currentsteps(FB_MOTOR) == motor_get_totalsteps(FB_MOTOR))
        {
            motor_set_state(FB_MOTOR, MOTOR_STOP);
            motor_set_currentsteps(FB_MOTOR, 0);
            TIM_Cmd(TIM2,DISABLE);
        }
    }
    
    if(TIM_GetITStatus(TIM2,TIM_IT_CC3) != RESET)   //
    {
		//要手动的清理中断标志位
		TIM_ClearITPendingBit(TIM2,TIM_IT_CC3);  

        if(motor_get_state(ADF_MOTOR) != MOTOR_STOP)
        {
            motor_step_inc(ADF_MOTOR);
        }
        
        if((motor_get_state(ADF_MOTOR) == MOTOR_ACCEL)
            && (motor_get_currentsteps(ADF_MOTOR) < motor_get_accelsteps(ADF_MOTOR)))
        {
            timer2_change_pulsewidth3(-400);
        }
        else if((motor_get_state(ADF_MOTOR) == MOTOR_DECEL))
        {
            timer2_change_pulsewidth3(400);
        }

         /* motor状态机切换 */   
        if(motor_get_currentsteps(ADF_MOTOR) == motor_get_accelsteps(ADF_MOTOR))
        {
            motor_set_state(ADF_MOTOR, MOTOR_CONST);
        }
        else if((motor_get_state(ADF_MOTOR) == MOTOR_DECEL)
            && (motor_get_currentsteps(ADF_MOTOR) == motor_get_totalsteps(ADF_MOTOR)))
        {
            motor_set_state(ADF_MOTOR, MOTOR_STOP);
            motor_set_currentsteps(ADF_MOTOR, 0);
            motor_set_totalsteps(ADF_MOTOR, 0);
            TIM_Cmd(TIM2,DISABLE);
        }
	}
}

void TIM3_IRQHandler(void)
{
    //判断是否为定时器2产生的更新中断
	if(TIM_GetITStatus(TIM3, TIM_IT_Update) != RESET)
	{
        TIM_ClearITPendingBit(TIM3, TIM_IT_Update);
        
	}
    else if(TIM_GetITStatus(TIM3, TIM_IT_CC2) != RESET)   //比较中断，当CC2通道检测到计数值等于比较值就触发中断
	{
		//要手动的清理中断标志位
		TIM_ClearITPendingBit(TIM3, TIM_IT_CC2);
        
	}
}

