#ifndef TIM_H
#define TIM_H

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

void TimerInit(void);

int TimerStart(uint8_t timer_to_start);
int TimerStop(uint8_t timer_to_stop);
void timer2_set_pwm_pulsewidth(uint8_t channel, uint16_t value);


#endif
