#ifndef MOTOR_LOG_H
#define MOTOR_LOG_H

#include <stdint.h>

/*
 * MCU-to-PC curve log switch:
 *   0 = production build: no sampling, no ring buffer, no log printf
 *   1 = test build: enable START/DATA/END/TRIP upload
 */
#define MOTOR_LOG_ENABLE 0

#if MOTOR_LOG_ENABLE

void MotorLog_Init(void);
void MotorLog_Start(void);
void MotorLog_End(void);
void MotorLog_Trip(uint8_t fault);
void MotorLog_Tick1ms(void);
void MotorLog_Process(void);

#else

/*
 * Compile disabled calls into no-ops. This also removes the 1 ms sampling
 * overhead without requiring changes in ISR or main-loop source files.
 */
#define MotorLog_Init()             ((void)0)
#define MotorLog_Start()            ((void)0)
#define MotorLog_End()              ((void)0)
#define MotorLog_Trip(fault)        ((void)0)
#define MotorLog_Tick1ms()          ((void)0)
#define MotorLog_Process()          ((void)0)

#endif

#endif
