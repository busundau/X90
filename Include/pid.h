#ifndef TBK_Pid
#define TBK_Pid

#include "stdint.h"
void default_init(void);
void motor_algorithm(void);
void parm_init(void);
void uvw_check_function(void);

extern unsigned char 	G_BatteryStatus;
extern uint8_t			gu8StartSpeed;
#endif
