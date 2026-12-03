/*
 * KAOS-RT demo for the WCH CH32V203C8T6.
 * printf uses nonblocking SDI output by default. Build with SDI_PRINT=0
 * to select USART1 TX on PA9 with DMA.
 *
 * Adapted from the WCH SDK main.c example (V1.0.0, 2021/06/06).
 *
 * Copyright (c) 2021 Nanjing Qinheng Microelectronics Co., Ltd.
 * Attention: This software (modified or not) and binary are used for
 * microcontroller manufactured by Nanjing Qinheng Microelectronics.
 */

#include <inttypes.h>

#include "debug.h"
#include "fsm.h"

static uint32_t fsm_print_uptime(uint32_t state, fsm_events_t events);

/*********************************************************************
 * @fn      main
 *
 * @brief   Initialize the board and printf backend, then run KAOS-RT.
 *
 * @return  1 if the output backend or stdout initialization fails, 2 if startup output fails,
 *          or 3 if uptime reporting cannot be started.
 *          On successful startup, control stays in the dispatcher.
 */
int main(void)
{
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_1);
    SystemCoreClockUpdate();

    start_fsm();

    /* Let printf write directly into the backend's bounded queue. */
    if (setvbuf(stdout, NULL, _IONBF, 0) != 0)
    {
        return 1;
    }

#if (SDI_PRINT == SDI_PR_OPEN)
    if (!SDI_Printf_Enable())
    {
        return 1;
    }
    if (printf("KAOS-RT: %u MHz via SDI\r\n", (unsigned)(SystemCoreClock / 1000000U)) < 0)
    {
        return 2;
    }
#else
    if (!USART_Printf_Init(115200))
    {
        return 1;
    }
    if (printf("SystemClk:%" PRIu32 "\r\nChipID:%08" PRIx32 "\r\nThis is printf example\r\n",
               SystemCoreClock, DBGMCU_GetCHIPID()) < 0)
    {
        return 2;
    }
#endif

    if (set_fsm(FSM_Uptime, fsm_print_uptime) == NULL)
    {
        return 3;
    }

    const fsm_timer_id_t uptime_timer = add_periodical_timer(FSM_Uptime, fsm_duration_from_ms(1000U), to_events_set(Sys_Timeout));
    if (fsm_timer_is_valid(uptime_timer) == 0U)
    {
        return 3;
    }

    main_fsm();
}

static uint32_t fsm_print_uptime(uint32_t state, fsm_events_t events)
{
    if (have_event(events, Sys_Timeout) != 0U)
    {
        const uint32_t uptime_sec = (uint32_t)(port_uptime_usec() / UINT64_C(1000000));
        (void)printf("uptime: %" PRIu32 " s\r\n", uptime_sec);
    }

    return state;
}
