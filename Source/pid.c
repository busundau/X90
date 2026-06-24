#include <stdio.h>
#include "M051Series.h"
#include "string.h"
#include "PtsPta_TypeDef.h"
#include "PtsPta_Global.h"
#include "pid.h"
#include <stdint.h>
#include <stdbool.h>
///////////////////////////////////////////!!!!!!! !!! this code effect low v protection function have exist !!!
#define AVG_WINDOW 3
float current_buf[AVG_WINDOW] = {0};
uint8_t idx = 0;
float avg_current = 0;
void UpdateCurrent(float current_sample)
{
    int i;
    float sum = 0;
    current_buf[idx] = current_sample;
    idx = (idx + 1) % AVG_WINDOW;
    sum = 0;
    for (i = 0; i < AVG_WINDOW; i++)
        sum += current_buf[i];
    avg_current = sum / AVG_WINDOW;
}

////////////////////////////////////////////////////
typedef struct {
    float kp;
    float ki;
    float kd;
    float integral;
    float prev_error;
    int32_t out_min;
    int32_t out_max;
} PID_t;

float PID_Update(PID_t *pid, float target_rpm, float actual_rpm, float dt_sec)
{
	float error;
	 float derivative;
	float output;
     error = target_rpm - actual_rpm;

    // I
    pid->integral += error * dt_sec;

    // D
     derivative = (error - pid->prev_error) / dt_sec;

    // PID output
     output =
        pid->kp * error +
        pid->ki * pid->integral +
        pid->kd * derivative;

    // output limit + anti-windup
    if(output > pid->out_max)
    {
        output = pid->out_max;
        pid->integral -= error * dt_sec;
    }
    else if(output < pid->out_min)
    {
        output = pid->out_min;
        pid->integral -= error * dt_sec;
    }

    pid->prev_error = error;

    return output;   // 回傳 PWM duty
}
PID_t motor_pid_Hi = {
    0.232f,     // kp
    0.011f,    // ki
    0.0f,     // kd
    0,        // integral
    0,        // prev_error
    0,        // out_min
    2210      // out_max
};

PID_t motor_pid_Lo = {
    0.0034f,     // kp
    0.0018f,    // ki
    0.0f,     // kd
    0,        // integral
    0,        // prev_error
    0,        // out_min
    2210      // out_max
};

uint16_t aaa_ccw_even[200]={0};



uint32_t varcount = 0;

extern unsigned int G_Current;
extern unsigned int L_TargetCount;
extern unsigned int G_StallCnt;
extern unsigned char errorflag;
void delayms(uint32_t ms)
{
    CLK_SysTickDelay(ms * 1000);
}



extern uint32_t tim2_g_u32Tick_222;
extern uint32_t tim2_g_u32Tick;
void motor_algorithm_LO(void) // 馬達演算法
{

      if (tim2_g_u32Tick > 0)
    {
        tim2_g_u32Tick = 0;
			tim2_g_u32Tick_222++;
       
        if (G_Direction == _CW) // 正轉部分
        {
          
                    G_PwmCMR = PID_Update(&motor_pid_Lo,
                           650,
                           G_ScrewRPM,
                           1.0f);   // 1s 執行一次
					 if(varcount<200)
								{
					      aaa_ccw_even[varcount]=G_ScrewRPM;
								varcount++;
								}
          
           
        }
        else // 反轉部分 if (G_Direction == _CCW) //
        {
           
              G_PwmCMR = PID_Update(&motor_pid_Lo,
                           650,
                           G_ScrewRPM,
                           1.0f);   // 1s 執行一次
					if(varcount<200)
								{
					      aaa_ccw_even[varcount]=G_ScrewRPM;
								varcount++;
								}
         
        }
    }
}

void motor_algorithm_HI(void) // 馬達演算法
{

    if (tim2_g_u32Tick > 0)
    {
        tim2_g_u32Tick = 0;
			tim2_g_u32Tick_222++;
      
        if (G_Direction == _CW) // 正轉部分
        {
          
								G_PwmCMR = PID_Update(&motor_pid_Hi,
                           1000,
                           G_ScrewRPM,
                           1.0f);   // 1s 執行一次
               
					      if(varcount<200)
								{
					      aaa_ccw_even[varcount]=G_ScrewRPM;
								varcount++;
								}
								
          
        }
        else 
        {
         
               	G_PwmCMR = PID_Update(&motor_pid_Hi,
                           1000,
                           G_ScrewRPM,
                           1.0f);   // 1s 執行一次
							  if(varcount<200)
								{
					      aaa_ccw_even[varcount]=G_ScrewRPM;
								varcount++;
							}
          
       }
    }
}


extern uint16_t aaa_ccw_even[200];
extern uint32_t tim2_g_u32Tick;
extern uint32_t tim2_g_u32Tick_222;
extern uint8_t stall_flag;
void default_init(void) // 每次解除按壓馬達按鍵還原參數值
{
    int i, i2;
/*if(varcount>0)
		 {
			
			 printf("G_ScrewRPM\r\n");
			 for(i=0;i<varcount;i++)
				{
					printf("%03dms %04d\r\n",i+1,aaa_ccw_even[i]);
					aaa_ccw_even[i]=0;
					
					
			  }
				printf("totaltime=%dms\r\n",tim2_g_u32Tick_222);

		 }
		 */
	if(varcount>0)
		 {
			
			// printf("G_ScrewRPM\r\n");
			 for(i=0;i<varcount;i++)
				{
				//	printf("%03dms %04d\r\n",i+1,aaa_ccw_even[i]);
					aaa_ccw_even[i]=0;
					
					
			  }
			//	printf("totaltime=%dms\r\n",tim2_g_u32Tick_222);

		 }
		 
		 tim2_g_u32Tick_222=0;
    L_TargetCount = 42;
 
    G_StallCnt = 0;
    G_PwmCMR = 0;
    G_ScrewRPM = 0;
    varcount = 0;
    stall_flag = 0;
 
}

/*
void uvw_check_function(void) // uvw異常的判斷程式
{

    if (gu8StartSpeed == HI)
    {
        if (G_StallCnt > 10 && G_MotorStatus == eMotorStatus_Normal && HI_count_300ms < 20)
        {
            errorflag = eBehaving_Uvw_Error; // 1.eBehaving_eBehaving_Uvw_Error
            G_BuzzerLED = errorflag;
            Buzzer_LED_Behaving(&G_BuzzerLED);
        }
    }
    else
    {
        if (G_StallCnt > 10 && G_MotorStatus == eMotorStatus_Normal && LO_count_300ms < 20)
        {
            errorflag = eBehaving_Uvw_Error; // 1.eBehaving_eBehaving_Uvw_Error
            G_BuzzerLED = errorflag;
            Buzzer_LED_Behaving(&G_BuzzerLED);
        }
    }
}
*/
