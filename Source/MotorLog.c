#include <stdio.h>
#include "M051Series.h"
#include "PtsPta_Global.h"
#include "PtsPta_TypeDef.h"
#include "MotorLog.h"

#if MOTOR_LOG_ENABLE

#define MOTOR_LOG_BUF_SIZE           96U
#define MOTOR_LOG_SAMPLE_MS          10U
#define MOTOR_LOG_POST_RELEASE_MS    1000U

#define MOTOR_LOG_EVENT_DATA     0U
#define MOTOR_LOG_EVENT_START    1U
#define MOTOR_LOG_EVENT_END      2U
#define MOTOR_LOG_EVENT_TRIP     3U

#define MOTOR_LOG_FAULT_NONE                 0U
#define MOTOR_LOG_FAULT_OVER_CURRENT         1U
#define MOTOR_LOG_FAULT_STALL_OR_START_FAIL  5U
#define MOTOR_LOG_FAULT_OVER_TEMP            6U

/*
 * Separate arrays avoid structure padding and keep the 96-sample buffer small:
 * 96 * 17 bytes = 1632 bytes.
 */
static volatile uint32_t g_log_time[MOTOR_LOG_BUF_SIZE];
static volatile uint16_t g_log_rpm[MOTOR_LOG_BUF_SIZE];
static volatile uint16_t g_log_current[MOTOR_LOG_BUF_SIZE];
static volatile uint16_t g_log_pwm[MOTOR_LOG_BUF_SIZE];
static volatile uint16_t g_log_voltage[MOTOR_LOG_BUF_SIZE];
static volatile uint8_t g_log_event[MOTOR_LOG_BUF_SIZE];
static volatile uint8_t g_log_state[MOTOR_LOG_BUF_SIZE];
static volatile uint8_t g_log_fault[MOTOR_LOG_BUF_SIZE];
static volatile uint8_t g_log_hall[MOTOR_LOG_BUF_SIZE];
static volatile uint8_t g_log_step[MOTOR_LOG_BUF_SIZE];

static volatile uint32_t g_log_ms;
static volatile uint8_t g_log_wr;
static volatile uint8_t g_log_rd;
static volatile uint8_t g_log_active;
static volatile uint8_t g_log_sample_count;
static volatile uint8_t g_log_overflow;
static volatile uint16_t g_log_end_delay_ms;

static uint8_t MotorLog_NextIndex(uint8_t index)
{
    index++;
    if (index >= MOTOR_LOG_BUF_SIZE)
    {
        index = 0U;
    }
    return index;
}

static uint8_t MotorLog_GetCommutationStep(uint8_t hall)
{
    if (G_Direction == _CW)
    {
        switch (hall)
        {
        case 1U: return 1U;
        case 3U: return 2U;
        case 2U: return 3U;
        case 6U: return 4U;
        case 4U: return 5U;
        case 5U: return 6U;
        default: return 0U;
        }
    }

    if (G_Direction == _CCW)
    {
        switch (hall)
        {
        case 1U: return 1U;
        case 5U: return 2U;
        case 4U: return 3U;
        case 6U: return 4U;
        case 2U: return 5U;
        case 3U: return 6U;
        default: return 0U;
        }
    }

    return 0U;
}

static uint8_t MotorLog_GetFaultCode(void)
{
    switch (G_MotorStatus)
    {
    case eMotorStatus_OverCurrent:
        return MOTOR_LOG_FAULT_OVER_CURRENT;

    case eMotorStatus_Stall:
    case eMotorStatus_Stop:
        return MOTOR_LOG_FAULT_STALL_OR_START_FAIL;

    case eMotorStatus_Over100:
    case eMotorStatus_Over90_100:
        return MOTOR_LOG_FAULT_OVER_TEMP;

    default:
        return MOTOR_LOG_FAULT_NONE;
    }
}

static void MotorLog_Push(uint8_t event, uint8_t fault)
{
    uint8_t next_wr;
    uint8_t hall;

    next_wr = MotorLog_NextIndex(g_log_wr);
    if (next_wr == g_log_rd)
    {
        g_log_overflow = 1U;
        return;
    }

    g_log_time[g_log_wr] = g_log_ms;
    g_log_rpm[g_log_wr] = (uint16_t)G_ScrewRPM;
    g_log_current[g_log_wr] = (uint16_t)G_Current;
    g_log_pwm[g_log_wr] = (uint16_t)G_PwmCMR;
    g_log_voltage[g_log_wr] = (uint16_t)G_Voltage_Battery;
    g_log_event[g_log_wr] = event;
    g_log_state[g_log_wr] = (uint8_t)G_MotorStatus;
    g_log_fault[g_log_wr] = fault;
    hall = (uint8_t)HALL_STATUS;
    g_log_hall[g_log_wr] = hall;
    g_log_step[g_log_wr] = MotorLog_GetCommutationStep(hall);
    g_log_wr = next_wr;
}

void MotorLog_Init(void)
{
    __disable_irq();
    g_log_ms = 0U;
    g_log_wr = 0U;
    g_log_rd = 0U;
    g_log_active = 0U;
    g_log_sample_count = 0U;
    g_log_overflow = 0U;
    g_log_end_delay_ms = 0U;
    __enable_irq();
}

void MotorLog_Start(void)
{
    __disable_irq();
    if (g_log_active == 0U)
    {
        g_log_sample_count = 0U;
        g_log_overflow = 0U;
        g_log_end_delay_ms = 0U;
        g_log_active = 1U;
        MotorLog_Push(MOTOR_LOG_EVENT_START, 0U);
    }
    else if (g_log_end_delay_ms != 0U)
    {
        /*
         * Trigger was pressed again during the one-second tail.
         * Close the previous curve and immediately begin a new one without
         * discarding any queued samples.
         */
        MotorLog_Push(MOTOR_LOG_EVENT_END, 0U);
        MotorLog_Push(MOTOR_LOG_EVENT_START, 0U);
        g_log_sample_count = 0U;
        g_log_end_delay_ms = 0U;
    }
    __enable_irq();
}

void MotorLog_End(void)
{
    __disable_irq();
    if ((g_log_active != 0U) &&
        (StartButton == Up) &&
        (g_log_end_delay_ms == 0U))
    {
        /*
         * Keep sampling for one second after trigger release. Repeated calls
         * while the button remains Up do not restart this countdown.
         */
        g_log_end_delay_ms = MOTOR_LOG_POST_RELEASE_MS;
    }
    __enable_irq();
}

void MotorLog_Trip(uint8_t fault)
{
    __disable_irq();
    if (g_log_active != 0U)
    {
        MotorLog_Push(MOTOR_LOG_EVENT_TRIP, fault);
        g_log_active = 0U;
        g_log_sample_count = 0U;
        g_log_end_delay_ms = 0U;
    }
    __enable_irq();
}

void MotorLog_Tick1ms(void)
{
    g_log_ms++;

    if (g_log_active == 0U)
    {
        g_log_sample_count = 0U;
        g_log_end_delay_ms = 0U;
        return;
    }

    g_log_sample_count++;
    if (g_log_sample_count >= MOTOR_LOG_SAMPLE_MS)
    {
        g_log_sample_count = 0U;
        MotorLog_Push(MOTOR_LOG_EVENT_DATA, MotorLog_GetFaultCode());
    }

    if (g_log_end_delay_ms != 0U)
    {
        g_log_end_delay_ms--;
        if (g_log_end_delay_ms == 0U)
        {
            MotorLog_Push(MOTOR_LOG_EVENT_END, 0U);
            g_log_active = 0U;
            g_log_sample_count = 0U;
        }
    }
}

void MotorLog_Process(void)
{
    uint32_t time_ms;
    uint16_t rpm;
    uint16_t current;
    uint16_t pwm;
    uint16_t voltage;
    uint8_t event;
    uint8_t state;
    uint8_t fault;
    uint8_t hall;
    uint8_t step;
    uint8_t overflow;

    /*
     * Trigger directly controls one log session:
     * Down starts a new session once; Up begins the one-second tail capture.
     */
    if (StartButton == Down)
    {
        MotorLog_Start();
    }
    else if (StartButton == Up)
    {
        MotorLog_End();
    }

    /*
     * Convert a protection-state transition into one queued TRIP snapshot.
     * UART output still happens only below, in the main loop.
     */
    if ((g_log_active != 0U) && (G_MotorStatus != eMotorStatus_Normal))
    {
        MotorLog_Trip(MotorLog_GetFaultCode());
    }

    __disable_irq();
    if (g_log_rd == g_log_wr)
    {
        overflow = g_log_overflow;
        g_log_overflow = 0U;
        __enable_irq();

        if (overflow != 0U)
        {
            printf("OVERFLOW,%lu\r\n", (unsigned long)g_log_ms);
        }
        return;
    }

    time_ms = g_log_time[g_log_rd];
    rpm = g_log_rpm[g_log_rd];
    current = g_log_current[g_log_rd];
    pwm = g_log_pwm[g_log_rd];
    voltage = g_log_voltage[g_log_rd];
    event = g_log_event[g_log_rd];
    state = g_log_state[g_log_rd];
    fault = g_log_fault[g_log_rd];
    hall = g_log_hall[g_log_rd];
    step = g_log_step[g_log_rd];
    g_log_rd = MotorLog_NextIndex(g_log_rd);
    __enable_irq();

    if (event == MOTOR_LOG_EVENT_START)
    {
        printf("START,%lu\r\n", (unsigned long)time_ms);
    }
    else if (event == MOTOR_LOG_EVENT_END)
    {
        printf("END,%lu\r\n", (unsigned long)time_ms);
    }
    else if (event == MOTOR_LOG_EVENT_TRIP)
    {
        printf("TRIP,%lu,%u,%u,%u,%u,%u,%u,%u,%u\r\n",
               (unsigned long)time_ms,
               (unsigned int)rpm,
               (unsigned int)current,
               (unsigned int)pwm,
               (unsigned int)voltage,
               (unsigned int)state,
               (unsigned int)fault,
               (unsigned int)hall,
               (unsigned int)step);
    }
    else
    {
        printf("DATA,%lu,%u,%u,%u,%u,%u,%u,%u,%u\r\n",
               (unsigned long)time_ms,
               (unsigned int)rpm,
               (unsigned int)current,
               (unsigned int)pwm,
               (unsigned int)voltage,
               (unsigned int)state,
               (unsigned int)fault,
               (unsigned int)hall,
               (unsigned int)step);
    }
}

#endif
