/*
 * printf backends for the KAOS-RT CH32V203C8T6 demo.
 * The default SDI backend queues bytes for a KAOS-RT state machine.
 * Build with SDI_PRINT=0 to send printf output through USART.
 *
 * Adapted from the WCH SDK debug.c (V1.0.0, 2021/06/06).
 *
 * Copyright (c) 2021 Nanjing Qinheng Microelectronics Co., Ltd.
 * Attention: This software (modified or not) and binary are used for
 * microcontroller manufactured by Nanjing Qinheng Microelectronics.
 */

#include "debug.h"
#if (SDI_PRINT == SDI_PR_OPEN)
#include <errno.h>

#include "fsm.h"
#endif

#define DEBUG_DATA0_ADDRESS  ((volatile uint32_t*)0xE0000380)
#define DEBUG_DATA1_ADDRESS  ((volatile uint32_t*)0xE0000384)

/*********************************************************************
 * @fn      USART_Printf_Init
 *
 * @brief   Initializes the USARTx peripheral.
 *
 * @param   baudrate - USART communication baud rate.
 *
 * @return  None
 */
void USART_Printf_Init(uint32_t baudrate)
{
    GPIO_InitTypeDef  GPIO_InitStructure;
    USART_InitTypeDef USART_InitStructure;

#if(DEBUG == DEBUG_UART1)
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1 | RCC_APB2Periph_GPIOA, ENABLE);

    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_9;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

#elif(DEBUG == DEBUG_UART2)
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART2, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);

    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_2;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

#elif(DEBUG == DEBUG_UART3)
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART3, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);

    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_10;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;
    GPIO_Init(GPIOB, &GPIO_InitStructure);

#endif

    USART_InitStructure.USART_BaudRate = baudrate;
    USART_InitStructure.USART_WordLength = USART_WordLength_8b;
    USART_InitStructure.USART_StopBits = USART_StopBits_1;
    USART_InitStructure.USART_Parity = USART_Parity_No;
    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_InitStructure.USART_Mode = USART_Mode_Tx;

#if(DEBUG == DEBUG_UART1)
    USART_Init(USART1, &USART_InitStructure);
    USART_Cmd(USART1, ENABLE);

#elif(DEBUG == DEBUG_UART2)
    USART_Init(USART2, &USART_InitStructure);
    USART_Cmd(USART2, ENABLE);

#elif(DEBUG == DEBUG_UART3)
    USART_Init(USART3, &USART_InitStructure);
    USART_Cmd(USART3, ENABLE);

#endif
}

#if (SDI_PRINT == SDI_PR_OPEN)
enum
{
    SDI_LOG_CAPACITY = 32,
    SDI_FRAME_CAPACITY = 7
};

static uint8_t sdi_log_buffer[SDI_LOG_CAPACITY];
static uint32_t sdi_log_head;
static uint32_t sdi_log_size;
static fsm_timer_id_t sdi_log_timer;
static bool sdi_log_ready;

/* A busy mailbox is checked again at the next timer event. */
static uint32_t sdi_log_fsm(uint32_t state, fsm_events_t events)
{
    if ((have_event(events, Sys_Timeout) != 0U) && (sdi_log_size != 0U) && (*DEBUG_DATA0_ADDRESS == 0U))
    {
        const uint32_t count = (sdi_log_size < SDI_FRAME_CAPACITY) ? sdi_log_size : SDI_FRAME_CAPACITY;
        uint32_t data0 = count;
        uint32_t data1 = 0U;

        /* DATA0 holds length and bytes 0-2. DATA1 holds bytes 3-6. */
        for (uint32_t i = 0U; i < count; ++i)
        {
            const uint32_t byte = sdi_log_buffer[(sdi_log_head + i) % SDI_LOG_CAPACITY];
            if (i < 3U)
            {
                data0 |= byte << ((i + 1U) * 8U);
            }
            else
            {
                data1 |= byte << ((i - 3U) * 8U);
            }
        }

        *DEBUG_DATA1_ADDRESS = data1;
        *DEBUG_DATA0_ADDRESS = data0;
        sdi_log_head = (sdi_log_head + count) % SDI_LOG_CAPACITY;
        sdi_log_size -= count;

        if (sdi_log_size == 0U)
        {
            (void)remove_timer(sdi_log_timer);
        }
    }

    return state;
}

bool SDI_Printf_Enable(void)
{
    sdi_log_ready = (set_fsm(FSM_SdiLog, sdi_log_fsm) != NULL);

    if (sdi_log_ready)
    {
        *DEBUG_DATA0_ADDRESS = 0U;
        sdi_log_head = 0U;
        sdi_log_size = 0U;
    }

    return sdi_log_ready;
}
#endif

/*********************************************************************
 * @fn      _write
 *
 * @brief   Support Printf Function
 *
 * @param   buf - Bytes to send.
 *          size - Byte count.
 *
 * @return  Number of bytes accepted, or -1 on an SDI write error.
 */
__attribute__((used))
int _write(int fd, char *buf, int size)
{
    (void)fd;
    int written = size;

#if (SDI_PRINT == SDI_PR_OPEN)
    if ((size < 0) || ((size > 0) && (buf == NULL)))
    {
        errno = EINVAL;
        written = -1;
    }
    else if (size > 0)
    {
        written = -1;
        if (!sdi_log_ready)
        {
            errno = EIO;
        }
        else if ((uint32_t)size > (SDI_LOG_CAPACITY - sdi_log_size))
        {
            errno = EAGAIN;
        }
        else
        {
            /* Reserve a retry timer before accepting the first bytes. */
            if (sdi_log_size == 0U)
            {
                sdi_log_timer = add_periodical_timer(FSM_SdiLog, fsm_duration_from_ms(1U), to_events_set(Sys_Timeout));
            }

            if (fsm_timer_is_valid(sdi_log_timer) != 0U)
            {
                const uint32_t tail = (sdi_log_head + sdi_log_size) % SDI_LOG_CAPACITY;
                for (uint32_t i = 0U; i < (uint32_t)size; ++i)
                {
                    sdi_log_buffer[(tail + i) % SDI_LOG_CAPACITY] = (uint8_t)buf[i];
                }
                sdi_log_size += (uint32_t)size;
                written = size;
            }
            else
            {
                errno = EAGAIN;
            }
        }
    }
#else
    for(int i = 0; i < size; i++){
#if(DEBUG == DEBUG_UART1)
        while(USART_GetFlagStatus(USART1, USART_FLAG_TC) == RESET);
        USART_SendData(USART1, *buf++);
#elif(DEBUG == DEBUG_UART2)
        while(USART_GetFlagStatus(USART2, USART_FLAG_TC) == RESET);
        USART_SendData(USART2, *buf++);
#elif(DEBUG == DEBUG_UART3)
        while(USART_GetFlagStatus(USART3, USART_FLAG_TC) == RESET);
        USART_SendData(USART3, *buf++);
#endif
    }
#endif
    return written;
}

/*********************************************************************
 * @fn      _sbrk
 *
 * @brief   Change the spatial position of data segment.
 *
 * @return  size: Data length
 */
__attribute__((used))
void *_sbrk(ptrdiff_t incr)
{
    extern char _end[];
    extern char _heap_end[];
    static char *curbrk = _end;

    if ((curbrk + incr < _end) || (curbrk + incr > _heap_end))
    return NULL - 1;

    curbrk += incr;
    return curbrk - incr;
}
