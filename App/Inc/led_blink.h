/******************************************************************************
 * led_blink.h
 *
 * Demo: KEY (PA0, EXTI0) selects the blink rate of LED (PB2).
 *
 * Shows the three moving parts of the skeleton working together:
 *
 *   periodic timer (TIM4, 10 ms)  v_led_blink_tick() counts ticks and posts
 *                                 JOB_LED_BLINK each time the count reaches
 *                                 the terminal count
 *   job queue / dispatcher        JOB_LED_BLINK -> v_led_blink_toggle()
 *   EXTI (exti.c)                 each debounced KEY press steps the terminal
 *                                 count 50 -> 25 -> 10 -> 50 ... (500, 250,
 *                                 100 ms per toggle)
 *
 * Build switch: DEV_CONFIG_LED_BLINK_DEMO in device_config.h. Undefined or 0
 * compiles every function below to an empty inline stub, so the call sites in
 * app_main.c and exti.c need no #if of their own. exti.c's HAL callback stays
 * in either way.
 ******************************************************************************/

#ifndef LED_BLINK_H
#define LED_BLINK_H

#include <stdint.h>

#include "device_config.h"

#if defined(DEV_CONFIG_LED_BLINK_DEMO) && (DEV_CONFIG_LED_BLINK_DEMO != 0)
#define LED_BLINK_DEMO_ENABLED          1
#else
#define LED_BLINK_DEMO_ENABLED          0
#endif

// Terminal count at reset, in periodic-timer ticks (PERIODIC_TIMER_INTERVAL_MS
// each): 50 ticks = 500 ms between toggles.

#define LED_BLINK_TERMINAL_COUNT_DEFAULT    50U

#if LED_BLINK_DEMO_ENABLED

// Periodic-timer ISR context. Call once per tick.
extern void v_led_blink_tick(void);

// Any context. Ticks between toggles. A change takes effect on the next tick:
// a count already past the new value fires at once. 0 disables the blink and
// turns the LED off; the next KEY press (or a nonzero set) restarts it.
extern void v_led_blink_set_terminal_count(uint8_t u8_ticks);
extern uint8_t u8_led_blink_get_terminal_count(void);

// EXTI0 ISR context, one call per edge on KEY. Both edges are needed: the
// falling edge does nothing visible, but it feeds the debounce.
extern void v_led_blink_key_rising(void);
extern void v_led_blink_key_falling(void);

// Job context (v_process_next_job).
extern void v_led_blink_toggle(void);                       // JOB_LED_BLINK
extern void v_led_blink_report(uint16_t u16_period_ms);     // JOB_EXTI_REPORT

#else

static inline void v_led_blink_tick(void) {}
static inline void v_led_blink_set_terminal_count(uint8_t u8_ticks) { (void) u8_ticks; }
static inline uint8_t u8_led_blink_get_terminal_count(void) { return 0; }
static inline void v_led_blink_key_rising(void) {}
static inline void v_led_blink_key_falling(void) {}
static inline void v_led_blink_toggle(void) {}
static inline void v_led_blink_report(uint16_t u16_period_ms) { (void) u16_period_ms; }

#endif // LED_BLINK_DEMO_ENABLED

#endif // LED_BLINK_H
