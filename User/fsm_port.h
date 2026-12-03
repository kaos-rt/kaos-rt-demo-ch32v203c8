/*
 * fsm_port.h - KAOS-RT port for WCH CH32V20x.
 *
 * A single 64-bit QingKe V4 SysTick clocked by HCLK provides logical ticks,
 * application uptime, and profiling timestamps.
 * IRQ critical sections save and restore the QingKe interrupt state.
 */

#ifndef FSM_PORT_H_
#define FSM_PORT_H_

#include <stdint.h>

#include "ch32v20x.h"
#include "ch32v20x_rcc.h"
#include "fsm_config.h"

/*
 * The application board configuration owns the clock tree. Define this macro
 * in its build settings before including fsm.h; do not add a port default.
 */
#ifndef FSM_SYSTICK_CLOCK_HZ
#error "Define FSM_SYSTICK_CLOCK_HZ in the board build configuration as the active SysTick clock in Hz"
#endif

typedef uint32_t fsm_irq_state_t;
typedef uint64_t fsm_profile_tick_t;

#define FSM_PORT_WEAK __attribute__((weak))
#define FSM_PORT_EVENT_POLL_REQUIRES_IRQ_LOCK  0

/* Select AMOs for the full RISC-V A extension. Allow a build to opt out. */
#if !defined(FSM_PORT_ATOMIC_EVENTS) && defined(__riscv_atomic)
#define FSM_PORT_ATOMIC_EVENTS 1
#endif

#define FSM_PORT_IRQ_ENABLE_MASK UINT32_C(0x88)

/* QingKe V4 STK_CTLR bits without definitions in this WCH SDK. */
#define FSM_PORT_STK_CTLR_STE   (UINT32_C(1) << 0)
#define FSM_PORT_STK_CTLR_STRE  (UINT32_C(1) << 3)
#define FSM_PORT_STK_CTLR_INIT  (UINT32_C(1) << 5)

_Static_assert(((uint64_t)FSM_SYSTICK_CLOCK_HZ >= UINT64_C(1000000)) && ((uint64_t)FSM_SYSTICK_CLOCK_HZ <= UINT32_MAX),
    "FSM_SYSTICK_CLOCK_HZ must be in the range 1000000..UINT32_MAX");

_Static_assert(
    (FSM_SYSTICK_CLOCK_HZ % FSM_TICK_FREQ_HZ) == UINT32_C(0),
    "SysTick clock must be an integer multiple of FSM_TICK_FREQ_HZ");

_Static_assert(
    (FSM_SYSTICK_CLOCK_HZ % UINT32_C(1000000)) == UINT32_C(0),
    "SysTick clock must be an integer multiple of 1 MHz");

/* Number of hardware SysTick counts in one microsecond. */
#define PORT_UPTIME_TICKS_PER_USEC  (FSM_SYSTICK_CLOCK_HZ / UINT32_C(1000000))

/* Read the 64-bit SysTick counter in hardware ticks. */
static inline uint64_t fsm_port_systick_now(void)
{
    /* The SDK exposes CNT as uint64_t, but RV32 loads it in two parts. */
    const uint32_t high_before = (uint32_t)(SysTick->CNT >> 32U);
    uint32_t low = (uint32_t)SysTick->CNT;
    const uint32_t high_after = (uint32_t)(SysTick->CNT >> 32U);

    if (high_before != high_after)
    {
        low = (uint32_t)SysTick->CNT;
    }

    return ((uint64_t)high_after << 32) | (uint64_t)low;
}

static inline void fsm_port_time_init(void)
{
    SysTick->CTLR = UINT32_C(0);
    SysTick->SR = UINT32_C(0);
    SysTick->CNT = UINT64_C(0);
    SysTick->CMP = UINT64_MAX;
    SysTick->CTLR = FSM_PORT_STK_CTLR_STE | SysTick_CLKSource_HCLK | FSM_PORT_STK_CTLR_STRE | FSM_PORT_STK_CTLR_INIT;
}

/* Return elapsed logical ticks at FSM_TICK_FREQ_HZ, modulo 2^32. */
static inline fsm_time_t fsm_port_time_now(void)
{
    return (fsm_time_t){ .ticks = (uint32_t)(fsm_port_systick_now() / (uint64_t)(FSM_SYSTICK_CLOCK_HZ / FSM_TICK_FREQ_HZ)) };
}

/* Return whole microseconds since SysTick was last initialized. */
static inline uint64_t port_uptime_usec(void)
{
    return fsm_port_systick_now() / (uint64_t)PORT_UPTIME_TICKS_PER_USEC;
}

/* Profiling reuses the SysTick started by fsm_port_time_init(). */
static inline void fsm_port_profile_init(void)
{
}

/* Return a profiling timestamp in raw hardware SysTick ticks. */
static inline fsm_profile_tick_t fsm_port_profile_now(void)
{
    return fsm_port_systick_now();
}

/* QingKe gintenr (CSR 0x800) exposes MIE and MPIE in User mode. */
static inline fsm_irq_state_t fsm_port_irq_save(void)
{
    fsm_irq_state_t state;

    __asm volatile (
        "csrrc %0, 0x800, %1"
        : "=r" (state)
        : "r" (FSM_PORT_IRQ_ENABLE_MASK)
        : "memory");

    return state & FSM_PORT_IRQ_ENABLE_MASK;
}

static inline void fsm_port_irq_restore(fsm_irq_state_t state)
{
    __asm volatile (
        "csrw 0x800, %0"
        :
        : "r" (state)
        : "memory");
}

#endif /* FSM_PORT_H_ */
