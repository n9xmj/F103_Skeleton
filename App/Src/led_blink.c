/******************************************************************************
 * led_blink.c
 *
 * Demo: KEY (PA0, EXTI0) selects the blink rate of LED (PB2). See led_blink.h
 * for how the pieces fit together and for the build switch.
 ******************************************************************************/

#include "led_blink.h"

#if LED_BLINK_DEMO_ENABLED

#include "jobs.h"

/*============================================================================
 * PERIODIC TIMER SIDE
 *==========================================================================*/

// Written by the EXTI0 ISR (through the setter), read by the TIM4 ISR. A single
// byte is written in one store, so the reader always sees the old value or the
// new one, never a torn mix; no lock is needed.

static volatile uint8_t s_u8_terminal_count = LED_BLINK_TERMINAL_COUNT_DEFAULT;

void v_led_blink_tick(void)
{
    static uint8_t s_u8_count;          // touched only here, in the TIM4 ISR
    uint8_t u8_terminal = s_u8_terminal_count;  // one read of the volatile

    if (u8_terminal == 0U)              // blink disabled
    {
        s_u8_count = 0;
        return;
    }

    // ">=", not "==": if the terminal count drops below the running count
    // (50 -> 25 while the count is at 40), the next tick fires and restarts
    // rather than running on to 255 and wrapping.
    if (++s_u8_count >= u8_terminal)
    {
        s_u8_count = 0;
        v_job_add(NULL, JOB_LED_BLINK);
    }
}

void v_led_blink_set_terminal_count(uint8_t u8_ticks)
{
    s_u8_terminal_count = u8_ticks;

    // Disabling posts one more JOB_LED_BLINK so the LED is switched off in job
    // context, behind any toggle job already queued -- see v_led_blink_toggle().
    if (u8_ticks == 0U)
    {
        v_job_add(NULL, JOB_LED_BLINK);
    }
}

uint8_t u8_led_blink_get_terminal_count(void)
{
    return s_u8_terminal_count;
}

/*============================================================================
 * EXTI SIDE (KEY, PA0)
 *==========================================================================*/

// Press order of terminal counts. Entry 0 must match the reset default.

static const uint8_t s_au8_terminal_counts[] = { 50U, 25U, 10U };

#define TERMINAL_COUNT_STEPS \
    ((uint8_t) (sizeof(s_au8_terminal_counts) / sizeof(s_au8_terminal_counts[0])))

// Quiet-time debounce. An edge is genuine only if the line had been still for
// this long before it. Bounce -- on press OR release -- always follows another
// edge closely, so it is rejected; the first edge of a real press follows a
// long quiet spell, so it is accepted. Release bounce matters as much as press
// bounce: it produces rising edges too, and a fixed lockout after a press
// cannot cover it when the button is held longer than the lockout.
//
// The board has an RC filter on KEY already; this is insurance.

#define KEY_QUIET_MS                    30U

static uint32_t s_u32_last_edge_ms;     // EXTI0 ISR only

// Records this edge and reports whether the line was quiet before it. Every
// edge must come through here, accepted or not, or the quiet time is wrong.

static bool b_key_edge_after_quiet(void)
{
    uint32_t u32_now_ms = HAL_GetTick();
    bool b_quiet = (u32_now_ms - s_u32_last_edge_ms) >= KEY_QUIET_MS;

    s_u32_last_edge_ms = u32_now_ms;
    return b_quiet;
}

void v_led_blink_key_rising(void)
{
    static uint8_t s_u8_step;           // EXTI0 ISR only

    if (! b_key_edge_after_quiet())
    {
        return;
    }

    s_u8_step++;
    if (s_u8_step >= TERMINAL_COUNT_STEPS)
    {
        s_u8_step = 0;
    }
    v_led_blink_set_terminal_count(s_au8_terminal_counts[s_u8_step]);

    // No printing in an ISR: hand the report to the job loop.
    v_job_add_with_params(NULL, JOB_EXTI_REPORT, 0,
        (uint16_t) (s_au8_terminal_counts[s_u8_step] * PERIODIC_TIMER_INTERVAL_MS));
}

void v_led_blink_key_falling(void)
{
    (void) b_key_edge_after_quiet();    // no action; keeps the debounce honest
}

/*============================================================================
 * JOB SIDE
 *==========================================================================*/

// While disabled, every JOB_LED_BLINK drives the LED off instead of toggling,
// so a toggle that was already queued when the blink was disabled cannot leave
// it on. LED is active high (off at reset with PB2 low).

void v_led_blink_toggle(void)
{
    if (s_u8_terminal_count == 0U)
    {
        HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin, GPIO_PIN_RESET);
    }
    else
    {
        HAL_GPIO_TogglePin(LED_GPIO_Port, LED_Pin);
    }
}

void v_led_blink_report(uint16_t u16_period_ms)
{
    LOGCT(LOG_EXTI, "KEY: LED toggles every %u ms", u16_period_ms);
}

#endif // LED_BLINK_DEMO_ENABLED
