#ifndef DEVICE_H
#define DEVICE_H

/* device timer */
enum {
        TIMER2 = 2,
        TIMER3,
        TIMER4
};

void timer_set_pwm_mode(uint8_t mode);
void TimerInit(void);
int TimerStart(uint8_t timer_to_start);
int TimerStop(uint8_t timer_to_stop);
void ADVANCE_TIM_Init(void);

/* device uart */
/* 发送缓冲区 */
#define TX_BUF_SIZE  256
extern uint8_t g_tx_buffer[TX_BUF_SIZE];
extern volatile uint8_t g_tx_busy_flag; // 发送忙标志
/* 接收DMA缓存 */
#define RX_BUF_SIZE  256
extern uint8_t g_rx_dma_buf[RX_BUF_SIZE];      // DMA 搬运的目标缓冲区
extern volatile uint16_t rx_len;         // 记录本次接收到的数据长度

void UART1_DMA_Send(uint8_t *str, uint16_t len);
void uart1_restart_receive(void);
void UART_Init(void);

/* device motor */
struct pwm_param
{
    uint16_t duty;
    uint16_t period;
};

struct motor_param
{
    uint16_t cursteps;
    uint16_t accelsteps;
    uint16_t decelsteps;
    uint16_t conststeps;
    uint16_t totalsteps;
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

void motor_start(uint8_t type);
void motor_stop(uint8_t type);
void motor_config(struct stepmotor *pmotor);


#endif
