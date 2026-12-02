/*
 * KAOS-RT demo for the WCH CH32V203C8T6.
 * printf uses nonblocking SDI output by default. Build with SDI_PRINT=0
 * to select USART1 TX on PA9.
 *
 * Adapted from the WCH SDK main.c example (V1.0.0, 2021/06/06).
 *
 * Copyright (c) 2021 Nanjing Qinheng Microelectronics Co., Ltd.
 * Attention: This software (modified or not) and binary are used for
 * microcontroller manufactured by Nanjing Qinheng Microelectronics.
 */

#include "debug.h"
#include "fsm.h"

/* Global typedef */

/* Global define */

/* Global Variable */

/*********************************************************************
 * @fn      main
 *
 * @brief   Initialize the board and printf backend, then run KAOS-RT.
 *
 * @return  1 if SDI or stdout initialization fails, 2 if startup output fails.
 *          On successful startup, control stays in the dispatcher.
 */
int main(void)
{
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_1);
    SystemCoreClockUpdate();
    start_fsm();

#if (SDI_PRINT == SDI_PR_OPEN)
    /* Let printf write directly into the bounded SDI queue. */
    if (!SDI_Printf_Enable() || setvbuf(stdout, NULL, _IONBF, 0) != 0)
    {
        return 1;
    }
    if (printf("KAOS-RT: %u MHz via SDI\r\n", (unsigned)(SystemCoreClock / 1000000U)) < 0)
    {
        return 2;
    }
#else
    USART_Printf_Init(115200);
    printf("SystemClk:%d\r\n", SystemCoreClock);
    printf("ChipID:%08x\r\n", DBGMCU_GetCHIPID());
    printf("This is printf example\r\n");
#endif

    main_fsm();
}
