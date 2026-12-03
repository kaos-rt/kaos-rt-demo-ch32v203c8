#ifndef FSM_INSTANCE_H_
#define FSM_INSTANCE_H_

#include <stdint.h>

#include "system_ch32v20x.h"

#define FSM_SYSTICK_CLOCK_HZ SYSCLK_FREQ_96MHz_HSE

/* Application-owned static slots; lower values run earlier in each dispatcher pass. */
typedef enum
{
    FSM_Uptime,
    FSM_Printf,
    FSM_LAST
} fsm_id_t;

/* Event indices map directly to the per-FSM 32-bit event bitmap. */
typedef enum
{
    Sys_GeneralEvent = 0,
    Sys_Fault,
    Sys_Timeout,
    Uart_TxReleased,
    FSM_EVENT_COUNT
} fsm_event_t;

#endif /* FSM_INSTANCE_H_ */
