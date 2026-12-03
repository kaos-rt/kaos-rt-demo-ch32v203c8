/*
 * printf backends for the KAOS-RT CH32V203C8T6 demo.
 * The default SDI backend queues bytes for a KAOS-RT state machine.
 * Build with SDI_PRINT=0 to send printf output through USART and DMA.
 *
 * Adapted from the WCH SDK debug.c (V1.0.0, 2021/06/06).
 *
 * Copyright (c) 2021 Nanjing Qinheng Microelectronics Co., Ltd.
 * Attention: This software (modified or not) and binary are used for
 * microcontroller manufactured by Nanjing Qinheng Microelectronics.
 */

#include "debug.h"
#include <errno.h>
#include <string.h>

#include "fsm.h"

#define LOG_CAPACITY 64U

#if (SDI_PRINT == SDI_PR_OPEN)
#define DEBUG_DATA0_ADDRESS  ((volatile uint32_t*)0xE0000380)
#define DEBUG_DATA1_ADDRESS  ((volatile uint32_t*)0xE0000384)

enum
{
    SDI_FRAME_CAPACITY = 7
};

static uint8_t sdi_log_buffer[LOG_CAPACITY];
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
            const uint32_t byte = sdi_log_buffer[(sdi_log_head + i) % LOG_CAPACITY];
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
        sdi_log_head = (sdi_log_head + count) % LOG_CAPACITY;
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
    sdi_log_ready = (set_fsm(FSM_Printf, sdi_log_fsm) != NULL);

    if (sdi_log_ready)
    {
        *DEBUG_DATA0_ADDRESS = 0U;
        sdi_log_head = 0U;
        sdi_log_size = 0U;
    }

    return sdi_log_ready;
}
#else
#if (DEBUG == DEBUG_UART1)
#define UART_TX_USART USART1
#define UART_TX_GPIO GPIOA
#define UART_TX_PIN GPIO_Pin_9
#define UART_TX_DMA DMA1_Channel4
#define UART_TX_IRQ DMA1_Channel4_IRQn
#define UART_TX_HANDLER DMA1_Channel4_IRQHandler
#define UART_TX_DMA_FLAGS (DMA1_IT_TC4 | DMA1_IT_TE4)
#elif (DEBUG == DEBUG_UART2)
#define UART_TX_USART USART2
#define UART_TX_GPIO GPIOA
#define UART_TX_PIN GPIO_Pin_2
#define UART_TX_DMA DMA1_Channel7
#define UART_TX_IRQ DMA1_Channel7_IRQn
#define UART_TX_HANDLER DMA1_Channel7_IRQHandler
#define UART_TX_DMA_FLAGS (DMA1_IT_TC7 | DMA1_IT_TE7)
#elif (DEBUG == DEBUG_UART3)
#define UART_TX_USART USART3
#define UART_TX_GPIO GPIOB
#define UART_TX_PIN GPIO_Pin_10
#define UART_TX_DMA DMA1_Channel2
#define UART_TX_IRQ DMA1_Channel2_IRQn
#define UART_TX_HANDLER DMA1_Channel2_IRQHandler
#define UART_TX_DMA_FLAGS (DMA1_IT_TC2 | DMA1_IT_TE2)
#else
#error "Select DEBUG_UART1, DEBUG_UART2 or DEBUG_UART3"
#endif

/* DMA owns the first uart_tx_active bytes until the IRQ posts a release. */
static uint8_t uart_tx_buffer[LOG_CAPACITY];
static uint16_t uart_tx_size;
static uint16_t uart_tx_active;
static bool uart_tx_ready;

static uint32_t uart_tx_fsm(uint32_t state, fsm_events_t events)
{
    if ((have_event(events, Uart_TxReleased) != 0U) && (uart_tx_active != 0U))
    {
        uart_tx_size -= uart_tx_active;
        memmove(uart_tx_buffer, &uart_tx_buffer[uart_tx_active], uart_tx_size);
        uart_tx_active = 0U;
    }

    if ((uart_tx_active == 0U) && (uart_tx_size != 0U))
    {
        uart_tx_active = uart_tx_size;
        DMA_SetCurrDataCounter(UART_TX_DMA, uart_tx_active);
        /* Publish the bytes in SRAM before enabling DMA. */
        __asm volatile ("fence iorw, iorw" ::: "memory");
        DMA_Cmd(UART_TX_DMA, ENABLE);
    }

    return state;
}

void UART_TX_HANDLER(void) __attribute__((interrupt("WCH-Interrupt-fast")));

void UART_TX_HANDLER(void)
{
    if (DMA_GetITStatus(UART_TX_DMA_FLAGS) != RESET)
    {
        DMA_Cmd(UART_TX_DMA, DISABLE);
        DMA_ClearITPendingBit(UART_TX_DMA_FLAGS);
        (void)append_event(FSM_Printf, Uart_TxReleased);
    }
}

bool USART_Printf_Init(uint32_t baudrate)
{
    if (set_fsm(FSM_Printf, uart_tx_fsm) != NULL)
    {
#if (DEBUG == DEBUG_UART1)
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1 | RCC_APB2Periph_GPIOA, ENABLE);
#elif (DEBUG == DEBUG_UART2)
        RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART2, ENABLE);
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);
#elif (DEBUG == DEBUG_UART3)
        RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART3, ENABLE);
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
#endif
        RCC_AHBPeriphClockCmd(RCC_AHBPeriph_DMA1, ENABLE);

        GPIO_InitTypeDef gpio = {
            .GPIO_Pin = UART_TX_PIN,
            .GPIO_Speed = GPIO_Speed_50MHz,
            .GPIO_Mode = GPIO_Mode_AF_PP,
        };
        GPIO_Init(UART_TX_GPIO, &gpio);

        USART_InitTypeDef usart = {
            .USART_BaudRate = baudrate,
            .USART_WordLength = USART_WordLength_8b,
            .USART_StopBits = USART_StopBits_1,
            .USART_Parity = USART_Parity_No,
            .USART_Mode = USART_Mode_Tx,
            .USART_HardwareFlowControl = USART_HardwareFlowControl_None,
        };
        USART_Init(UART_TX_USART, &usart);

        DMA_InitTypeDef dma = {
            .DMA_PeripheralBaseAddr = (uintptr_t)&UART_TX_USART->DATAR,
            .DMA_MemoryBaseAddr = (uintptr_t)uart_tx_buffer,
            .DMA_DIR = DMA_DIR_PeripheralDST,
            .DMA_BufferSize = 0U,
            .DMA_PeripheralInc = DMA_PeripheralInc_Disable,
            .DMA_MemoryInc = DMA_MemoryInc_Enable,
            .DMA_PeripheralDataSize = DMA_PeripheralDataSize_Byte,
            .DMA_MemoryDataSize = DMA_MemoryDataSize_Byte,
            .DMA_Mode = DMA_Mode_Normal,
            .DMA_Priority = DMA_Priority_Low,
            .DMA_M2M = DMA_M2M_Disable,
        };
        DMA_DeInit(UART_TX_DMA);
        DMA_Init(UART_TX_DMA, &dma);
        DMA_ITConfig(UART_TX_DMA, DMA_IT_TC | DMA_IT_TE, ENABLE);
        NVIC_EnableIRQ(UART_TX_IRQ);
        USART_DMACmd(UART_TX_USART, USART_DMAReq_Tx, ENABLE);
        USART_Cmd(UART_TX_USART, ENABLE);
        uart_tx_ready = true;
    }

    return uart_tx_ready;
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
 * @return  Number of bytes accepted, or -1 if the bytes could not be queued.
 */
__attribute__((used))
int _write(int fd, char *buf, int size)
{
    (void)fd;
    int written = size;

    if ((size < 0) || ((size > 0) && (buf == NULL)))
    {
        errno = EINVAL;
        written = -1;
    }
    else if (size > 0)
    {
        written = -1;
#if (SDI_PRINT == SDI_PR_OPEN)
        if (!sdi_log_ready)
        {
            errno = EIO;
        }
        else if ((uint32_t)size > (LOG_CAPACITY - sdi_log_size))
        {
            errno = EAGAIN;
        }
        else
        {
            /* Reserve a retry timer before accepting the first bytes. */
            if (sdi_log_size == 0U)
            {
                sdi_log_timer = add_periodical_timer(FSM_Printf, fsm_duration_from_ms(1U), to_events_set(Sys_Timeout));
            }

            if (fsm_timer_is_valid(sdi_log_timer) != 0U)
            {
                const uint32_t tail = (sdi_log_head + sdi_log_size) % LOG_CAPACITY;
                for (uint32_t i = 0U; i < (uint32_t)size; ++i)
                {
                    sdi_log_buffer[(tail + i) % LOG_CAPACITY] = (uint8_t)buf[i];
                }
                sdi_log_size += (uint32_t)size;
                written = size;
            }
            else
            {
                errno = EAGAIN;
            }
        }
#else
        if (!uart_tx_ready)
        {
            errno = EIO;
        }
        else if ((size_t)size > sizeof uart_tx_buffer - uart_tx_size)
        {
            errno = EAGAIN;
        }
        else
        {
            memcpy(&uart_tx_buffer[uart_tx_size], buf, (size_t)size);
            uart_tx_size += (uint16_t)size;
            (void)append_event(FSM_Printf, Sys_GeneralEvent);
            written = size;
        }
#endif
    }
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
