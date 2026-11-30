/******************************************************************************
 * platform.h
 *
 * Generic hardware-interface macros and definitions (skeleton).
 ******************************************************************************/

#ifndef PLATFORM_H
#define PLATFORM_H

#include "stm32f1xx_ll_gpio.h"
#include "stm32f1xx_ll_exti.h"

//------------------------------------------------------------------------------
// Stringification
//------------------------------------------------------------------------------

// This is a "helper" macro for VSTR, it is not much use when used directly
// If you use STR(MACRONAME) in your code, you'll get the macro NAME in
// string form: "MACRONAME"

#define STR(s) #s

/// Use VSTR(macroname) to get the -value- of <macroname> in quoted-string form
// e.g. if you created this #define:
// #define FOO 1234
// and then use VSTR(FOO), you get the expanded value of FOO in string form
// in your code:
// "1234"

#define VSTR(s) STR(s)

//------------------------------------------------------------------------------
// Compiler/toolchain specific
//------------------------------------------------------------------------------

#define PACKED          __attribute__((packed))
#define MAYBE_UNUSED    __attribute__((unused))
#define NEVER_RETURNS   __attribute__((noreturn))

// Global interrupt control

#define SAVE_AND_DISABLE_INTERRUPTS() \
    uint32_t u32_primask = __get_PRIMASK(); \
    __disable_irq()

#define RESTORE_INTERRUPTS() \
    __set_PRIMASK(u32_primask)

#define ATOMIC_BLOCK_BEGIN \
do { \
    uint32_t u32_primask = __get_PRIMASK(); \
    __set_PRIMASK(1);

#define ATOMIC_BLOCK_END \
    __set_PRIMASK(u32_primask); \
} while(0);

// BM2N(mask) : Bitmask-to-number
// Returns number of trailing binary zeroes in <mask>
// 0x0010 0000 -> 20 : the least significant 20 bits are 0
// 0xFFF0 0000 -> 20 : bits 'above' the least significant 1-bit are don't-care
// 0x0000 0001 -> 0
// 0xF000 8000 -> 15
// 0x8000 0000 -> 31
#define BM2N(mask)     (__builtin_ctzl((uint32_t) (mask)))

//------------------------------------------------------------------------------
// Misc. constants
//------------------------------------------------------------------------------

#define US_IN_1S    1000000             // # microseconds in 1 second
#define MS_IN_1S    1000                // # milliseconds in 1 second

#define SYSTEM_TICK()       HAL_GetTick()

#define ELAPSED_TIME(ts)    (SYSTEM_TICK() - (ts))

// Cooperative polling hook, pumped by blocking waits (i_getline, v_delay_pump,
// the automation console's SCRIPT reader) so jobs and the watchdog keep running
// while a wait spins. The application provides v_app_polling_task(); it is a
// weak symbol so a portable module can call the macro whether or not any
// application supplied the hook -- an unresolved weak symbol resolves to 0 and
// the guard skips the call. Use the macro, never the bare symbol (an unguarded
// call to an unresolved weak symbol is a branch to address 0).

extern void v_app_polling_task(void) __attribute__((weak));

#define PUMP_POLLING_TASK()                     \
    do {                                        \
        if (v_app_polling_task != 0)            \
        {                                       \
            v_app_polling_task();               \
        }                                       \
    } while (0)

// Memory allocation sizes for NVM configuration and parameter storage
#define NVM_PARAM_RAM_SIZE              512

// NVM automatic commit delay - 10mS units
// See v_nvm_commit_check() in app_main.c
#define NVM_AUTO_COMMIT_DELAY           500     // 5 seconds (500 * 10mS)

//------------------------------------------------------------------------------
// MCU peripheral / IP block assignments
//------------------------------------------------------------------------------

// Console (debug) UART -- retargeted for stdio in main.c via v_stdio_retarget()
#define DEBUG_UART_HANDLE               huart2

// Periodic interrupt timer configuration
// TIM4: 72 MHz timer clock / (PSC 71 + 1) = 1 MHz, / (ARR 9999 + 1) = 100 Hz.
// Lowest NVIC priority (15) in CubeMX, below USART2 (8) and SysTick (0).

#define PERIODIC_INT_TIMER_HANDLE       htim4
#define PERIODIC_TIMER_INTERVAL_MS      10

// Microsecond delays (v_delay_us() in utils.c) use the Cortex-M3 DWT cycle
// counter, not a timer -- no TIM is reserved for them. See utils.c.

//------------------------------------------------------------------------------
// System / core control
//------------------------------------------------------------------------------

//#define KICK_WATCHDOG()         HAL_IWDG_Refresh(&hiwdg)
#define KICK_WATCHDOG()

#endif // PLATFORM_H
