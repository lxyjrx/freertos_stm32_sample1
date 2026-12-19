#ifndef MOTOR_H
#define MOTOR_H

#define MOTOR_ACCEL_STEPS   10
#define MOTOR_DECEL_STEPS   10
#define MOTOR_CONST_STEPS   10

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

uint16_t motor_get_accelsteps(uint8_t type);
uint16_t motor_get_decelsteps(uint8_t type);
void motor_set_totalsteps(uint8_t type, uint16_t steps);
uint16_t motor_get_totalsteps(uint8_t type);
void motor_set_currentsteps(uint8_t type, uint16_t steps);
uint16_t motor_get_currentsteps(uint8_t type);
uint16_t motor_conststage_last_step(void);
void motor_set_state(uint8_t type, uint8_t state);
uint8_t motor_get_state(uint8_t type);
void motor_step_inc(uint8_t type);



#endif
