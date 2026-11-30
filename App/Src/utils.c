/******************************************************************************
 * utils.c
 *
 * Utility functions that do not fall under any major operational category.
 ******************************************************************************/

#include "device_config.h"              // Includes debug_config.h, main.h, platform.h
#include "stdio_retarget.h"
#include "utils.h"
//#include <time.h>                       // For v_get_rtc_time; uses mktime()

//------------------------------------------------------------------------------

static const char *reset_source_str[RESET_TYPE_MAX] =
{
    [RESET_TYPE_UNKNOWN]    = "UNKNOWN",
    [RESET_TYPE_POWER]      = "BOR/POR",
    [RESET_TYPE_OPTION_BYTE] = "OPTION LOAD",
    [RESET_TYPE_PIN]        = "NRST PIN",
    [RESET_TYPE_SOFTWARE]   = "SOFTWARE",
    [RESET_TYPE_IWDG]       = "IND WATCHDOG",
    [RESET_TYPE_WWDG]       = "WIN WATCHDOG",
    [RESET_TYPE_LOW_POWER]  = "LOW POWER",
};

reset_source_t x_reset_source;

/******************************************************************************
 * void v_app_polling_task(void)
 *
 * This task is defined here as a weak stub. It is intended to be overridden
 * in user code, using it to feed background processing tasks during blocking
 * operations.
 * It is used in this API with i_getchar_blocking
 ******************************************************************************/

void __attribute__((weak)) v_app_polling_task(void)
{
    // Does nothing, intended to be overridden
}
    
/******************************************************************************
 * int i_getchar_blocking(void)
 *
 * Get a character from STDIN, blocking until something is received
 *
 * Returns:     Character received from STDIN
 ******************************************************************************/

int i_getchar_blocking(void)
{
    int i_char;

    do
    {
        v_app_polling_task();
        i_char = getchar();
    }
    while (i_char < 0);

    return i_char;
}

/******************************************************************************
 *
 ******************************************************************************/

enum
{
    GETLINE_IN_PROGRESS,
    GETLINE_NORMAL_EXIT,
    GETLINE_ESCAPE_EXIT,
};

int i_getline(char *p_c_entry, uint16_t u16_length_limit)
{
    int i_key;
    int i_len = 0;
    uint8_t u8_clear_line = 0;
    uint8_t u8_done = GETLINE_IN_PROGRESS;

    do
    {
        i_key = i_getchar_blocking();

        if (i_key == '\r')              // Return/Enter
        {
            /* Echo goes to stderr, the always-through channel, so line entry
             * stays visible even while stdout is muted (see stdio_retarget.c). */
            fputs("\r\n", stderr);
            u8_done = GETLINE_NORMAL_EXIT;
        }

        else if (i_key == '\b')         // Backspace
        {
            if (i_len > 0)
            {
                fputs("\b \b", stderr);
                i_len--;
            }
        }

        else if (i_key == 0x1B)         // ESCape
        {
            u8_clear_line = 1;
            u8_done = GETLINE_ESCAPE_EXIT;
        }

        else if (i_key == ('X' - 0x40)) // Ctrl-X (cancel/re-enter)
        {
            u8_clear_line = 1;
        }

        else if (i_key >= 0x20)         // Normal character
        {
            if (i_len < u16_length_limit)
            {
                fputc(i_key, stderr);
                p_c_entry[i_len] = (char) i_key;
                i_len++;
            }
        }

        if (u8_clear_line)
        {
            while (i_len > 0)
            {
                fputs("\b \b", stderr);
                i_len--;
            }
            u8_clear_line = 0;
            if (u8_done == GETLINE_ESCAPE_EXIT)
            {
                fputs("<Cancel>\r\n", stderr);
            }
        }
    }
    while (u8_done == GETLINE_IN_PROGRESS);

    p_c_entry[i_len] = 0;

    return (u8_done == GETLINE_ESCAPE_EXIT) ? -1 : i_len;
}

/******************************************************************************
 *
 ******************************************************************************/

void v_newline(void)
{
    putchar('\r');
    putchar('\n');
}


void v_conditional_newline(void)
{
    if (ui_stdout_chars_after_crlf())
    {
        v_newline();
    }
}

/******************************************************************************
 *
 ******************************************************************************/

void v_repeat_char(char c_char, int16_t i16_repeat)
{
    uint16_t u16_count = (i16_repeat >= 0) ? i16_repeat : -i16_repeat;
    for (; u16_count > 0; u16_count--)
    {
        putchar(c_char);
    }
    if (i16_repeat < 0)
    {
        v_newline();
    }
}

/******************************************************************************
 *
 ******************************************************************************/

uint8_t u8_hexchar_to_int(char c_digit)
{
    if ((c_digit >= '0') && (c_digit <= '9'))
    {
        return (uint8_t) (c_digit - '0');
    }
    if ((c_digit >= 'A') && (c_digit <= 'F'))
    {
        return (uint8_t) (c_digit - 'A' + 10);
    }
    if ((c_digit >= 'a') && (c_digit <= 'f'))
    {
        return (uint8_t) (c_digit - 'a' + 10);
    }

    return 0xFF;
}

/******************************************************************************
 *
 ******************************************************************************/

char u8_int_to_hexchar(uint8_t u8_digit)
{
    u8_digit &= 0x0F;
    if (u8_digit < 10)
    {
        return (char) (u8_digit + '0');
    }
    return (char) (u8_digit - 10 + 'A');
}

/******************************************************************************
 * v_delay_us_init(void) / v_delay_us(u16_microseconds)
 *
 * Busy-wait delays with 1 microsecond resolution, timed by the Cortex-M3 DWT
 * cycle counter (DWT->CYCCNT). No TIM peripheral is used or reserved.
 *
 * CYCCNT is a free-running 32-bit count of core clock cycles: at 72 MHz it
 * wraps every ~59.6 s, far beyond the longest delay (65535 us). The wait
 * compares an unsigned DIFFERENCE against the target, so a wrap during the
 * delay is harmless. Nothing else is disturbed: CYCCNT is never reset or
 * stopped, so a debugger or profiler reading it concurrently is unaffected.
 *
 * The cycle target comes from SystemCoreClock at call time, so a clock change
 * (e.g. HSI after STOP, before SystemClock_Config() restores the PLL) is
 * honoured as long as SystemCoreClock was updated -- which the HAL's
 * HAL_RCC_ClockConfig() does.
 *
 * Accuracy: +/- a few cycles of call/loop overhead, i.e. well under 1 us at
 * 72 MHz. Interrupts taken during the wait LENGTHEN it; mask them around the
 * call if an upper bound matters.
 *
 * The counter needs the trace block switched on (DEMCR.TRCENA) and CYCCNT
 * enabled. v_delay_us_init() does both; v_delay_us() also checks and enables
 * them lazily, so a missed init costs only the first call's few cycles. A
 * debugger connection may set TRCENA too -- setting it again is harmless.
 ******************************************************************************/

void v_delay_us_init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;     // trace block on (DWT clock)
    DWT->CYCCNT = 0U;                                   // only touched once, at init
    DWT->CTRL  |= DWT_CTRL_CYCCNTENA_Msk;               // start the cycle counter
}

void v_delay_us(uint16_t u16_microseconds)
{
    uint32_t u32_start;
    uint32_t u32_cycles;

    if (u16_microseconds == 0U)
    {
        return;
    }

    if ((DWT->CTRL & DWT_CTRL_CYCCNTENA_Msk) == 0U)
    {
        CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
        DWT->CTRL        |= DWT_CTRL_CYCCNTENA_Msk;
    }

    u32_start  = DWT->CYCCNT;
    u32_cycles = (SystemCoreClock / US_IN_1S) * (uint32_t) u16_microseconds;

    while ((DWT->CYCCNT - u32_start) < u32_cycles)
    {
    }
}

/******************************************************************************
 * void v_delay_pump(uint32_t u32_ticks)
 *
 * Blocking delay, like HAL_Delay(), but pumps v_app_polling_task() during
 * the delay interval. The tick interval is determined by the interval used
 * to feed the HAL uwTick counter, normally incremented on SysTick interrupts,
 * typically 1mS
 ******************************************************************************/

void v_delay_pump(uint32_t u32_ticks)
{
    uint32_t u32_timestamp = HAL_GetTick();
    do
    {
        v_app_polling_task();
    }
    while ((HAL_GetTick() - u32_timestamp) < u32_ticks);
}

/******************************************************************************
 *
 ******************************************************************************/

reset_type_t x_get_reset_source(void)
{
    uint8_t u8_reset_flags = (uint8_t) ((RCC->CSR & 0xFF000000) >> 24);
    if (u8_reset_flags == 0)
    {
        return x_reset_source.x_reset_type;
    }

    x_reset_source.u8_reset_flags = u8_reset_flags;
    x_reset_source.x_reset_type = RESET_TYPE_UNKNOWN;

    // The order of tests below is important! The PIN reset flag is set
    // in many cases due to NRST pin being driven low by the MCU when a
    // WWDG, IWDG, etc. reset is triggered. Hence test PIN reset flag
    // last!

    // STM32F1 RCC_CSR reset flags (bits 31:26): LPWRRSTF, WWDGRSTF, IWDGRSTF,
    // SFTRSTF, PORRSTF, PINRSTF. The F1 has no option-byte-load flag and no
    // separate BOR flag, so RESET_TYPE_OPTION_BYTE is never reported here.

    if (__HAL_RCC_GET_FLAG(RCC_FLAG_LPWRRST))
    {
        // Low power reset
        x_reset_source.x_reset_type = RESET_TYPE_LOW_POWER;
    }
    else if (__HAL_RCC_GET_FLAG(RCC_FLAG_PORRST))
    {
        // POR/PDR reset
        x_reset_source.x_reset_type = RESET_TYPE_POWER;
    }
    else if (__HAL_RCC_GET_FLAG(RCC_FLAG_SFTRST))
    {
        // Software reset
        x_reset_source.x_reset_type = RESET_TYPE_SOFTWARE;
    }
    else if (__HAL_RCC_GET_FLAG(RCC_FLAG_IWDGRST))
    {
        // Independent watchdog reset
        x_reset_source.x_reset_type = RESET_TYPE_IWDG;
    }
    else if (__HAL_RCC_GET_FLAG(RCC_FLAG_WWDGRST))
    {
        // Window watchdog reset
        x_reset_source.x_reset_type = RESET_TYPE_WWDG;
    }
    else if (__HAL_RCC_GET_FLAG(RCC_FLAG_PINRST))
    {
        // Pin reset (external NRST assert)
        x_reset_source.x_reset_type = RESET_TYPE_PIN;
    }

    // Clear all reset flags
    __HAL_RCC_CLEAR_RESET_FLAGS();

    return x_reset_source.x_reset_type;
}

/******************************************************************************
 *
 ******************************************************************************/

const char * pc_reset_source_description(reset_type_t  x_reset_type)
{
    if (x_reset_type >= RESET_TYPE_MAX)
    {
        x_reset_type  = RESET_TYPE_UNKNOWN;
    }
    return reset_source_str[x_reset_type];
}

/******************************************************************************
 *
 ******************************************************************************/

void v_flash_rdp_check(void)
{
    FLASH_OBProgramInitTypeDef flashConfig;
    HAL_StatusTypeDef flashStatus;

    // Unlock the Flash to enable the flash control register access
    HAL_FLASH_Unlock();

    // Unlock the Options Bytes
    HAL_FLASH_OB_Unlock();
    HAL_FLASHEx_OBGetConfig(&flashConfig);

    LOGCT(LOG_SYSTEM, "Flash RDP level: 0x%02lX", (unsigned long) flashConfig.RDPLevel);

    if (flashConfig.RDPLevel == OB_RDP_LEVEL_0)
    {
        flashConfig.OptionType = OPTIONBYTE_RDP;
        flashConfig.RDPLevel = OB_RDP_LEVEL_1;

        flashStatus = HAL_FLASHEx_OBProgram(&flashConfig);
        LOGCT(LOG_SYSTEM, "OB programmed, status %d", flashStatus);

        if (flashStatus == HAL_OK)
        {
            LOGCT(LOG_SYSTEM, "OB programmed, loading...");
            HAL_FLASHEx_OBGetConfig(&flashConfig);
            // Load the new option byte values. Doing this resets the MCU --
            // on the F1 HAL_FLASH_OB_Launch() is void (a system reset), so
            // there is no status to report; reaching the next line means it
            // did not take.
            HAL_FLASH_OB_Launch();
            LOGCT(LOG_SYSTEM, "OB_Launch() returned -- option bytes not reloaded");
        }
    }

//    HAL_FLASHEx_OBGetConfig(&flashConfig);

    // Lock the Options Bytes
    HAL_FLASH_OB_Lock();

    // Lock the Flash to disable the flash control register access
    HAL_FLASH_Lock();
}

/******************************************************************************
 *
 ******************************************************************************/

// Note: These functions modify the STM HAL tick counter (uwTick)
// This is the same value that is returned when HAL_GetTick() is called

//extern volatile uint32_t uwTick;

void v_system_tick_set(uint32_t u32_tick_set)
{
  ATOMIC_BLOCK_BEGIN
    uwTick = u32_tick_set;
  ATOMIC_BLOCK_END
}

void v_system_tick_add(uint32_t u32_tick_add)
{
  ATOMIC_BLOCK_BEGIN
    uwTick += u32_tick_add;
  ATOMIC_BLOCK_END
}

/******************************************************************************
 * RTC helpers -- STM32F1 implementation
 *
 * The F1 RTC is NOT the calendar RTC of the G0/G4/L4 families. It is a 32-bit
 * counter (CNT) clocked through a 20-bit prescaler (PRL/DIV), plus a 32-bit
 * alarm compare (ALR). It has no wakeup timer, no sub-second register and no
 * hardware calendar (the F1 HAL emulates a date in software). So:
 *
 *   - "hour time" is derived from CNT and the live prescaler divider DIV;
 *   - the "wakeup timer" is the ALARM: ALR = CNT + n, which fires on the
 *     counter's n-th increment from now. Its resolution is one counter period
 *     (1 s with the HAL's RTC_AUTO_1_SECOND prescaler), but the time to the
 *     FIRST increment is known to the RTCCLK cycle from DIV, so the elapsed
 *     time reported back is exact, not rounded;
 *   - waking from STOP uses the alarm's EXTI line 17 (RTC_Alarm_IRQn). Its
 *     vector handler lives in Core/Src/stm32f1xx_it.c (USER CODE 1).
 *
 * The prescaler registers PRLH/PRLL are WRITE-ONLY on the F1, so the prescaler
 * value is taken from the HAL handle's configuration -- the same value
 * HAL_RTC_Init() programmed -- rather than read back from hardware.
 *
 * These helpers read CNT/DIV/ALR at register level and never call
 * HAL_RTC_GetTime(): on the F1 that call rewrites CNT when it passes 24 h (its
 * software date roll-over), which would corrupt the elapsed-time arithmetic.
 ******************************************************************************/

#include "rtc.h"                        // hrtc

#define RTC_SYNC_TIMEOUT_LOOPS          100000U

// RTC prescaler reload value (PRL) as programmed by HAL_RTC_Init().
static uint32_t u32_rtc_prescaler(uint32_t u32_rtcclk_hz)
{
    return (hrtc.Init.AsynchPrediv == RTC_AUTO_1_SECOND)
           ? (u32_rtcclk_hz - 1U)
           : hrtc.Init.AsynchPrediv;
}

// Coherent snapshot of the counter and the prescaler divider. CNT and DIV are
// each split over two 16-bit registers and keep running while read, so re-read
// until CNT is stable across the DIV read.
static void v_rtc_snapshot(uint32_t *p_u32_cnt, uint32_t *p_u32_div)
{
    uint32_t u32_cnt_a;
    uint32_t u32_cnt_b;
    uint32_t u32_div;

    do
    {
        u32_cnt_a = ((uint32_t) RTC->CNTH << 16) | (RTC->CNTL & 0xFFFFU);
        u32_div   = ((uint32_t) (RTC->DIVH & 0x000FU) << 16) | (RTC->DIVL & 0xFFFFU);
        u32_cnt_b = ((uint32_t) RTC->CNTH << 16) | (RTC->CNTL & 0xFFFFU);
    }
    while (u32_cnt_a != u32_cnt_b);

    *p_u32_cnt = u32_cnt_a;
    *p_u32_div = u32_div;
}

// Wait for the last write to the RTC to complete (RTOFF). Bounded: RTOFF needs
// a running RTCCLK, and callers have already checked there is one.
static void v_rtc_wait_write_done(void)
{
    uint32_t u32_loops = RTC_SYNC_TIMEOUT_LOOPS;

    while (((RTC->CRL & RTC_CRL_RTOFF) == 0U) && (u32_loops-- > 0U))
    {
    }
}

/******************************************************************************
 *
 ******************************************************************************/

// Arms the RTC alarm for at least the requested interval, deriving every timing
// parameter from the RTC's current configuration rather than from compile-time
// constants. Only ALR and the alarm's interrupt plumbing are written.
//
// Returns the actual number of milliseconds that will elapse until the alarm
// fires (>= the request, rounded UP to the next counter increment), or 0 if it
// could not be armed (RTC has no running clock source).
//
// NOTE: If the RTC clock source is the internal RC (LSI), the elapsed time is
// subject to the F1 LSI tolerance, which is wide (30 to 60 kHz). This board
// runs the RTC from the 32.768 kHz LSE.

uint32_t u32_set_rtc_wakeup_timer(uint16_t u16_duration_ms)
{
    uint32_t u32_rtcclk_hz;
    uint32_t u32_prl;
    uint32_t u32_period_ms;
    uint32_t u32_cnt;
    uint32_t u32_div;
    uint32_t u32_first_ms;
    uint32_t u32_increments;
    uint32_t u32_alarm;

    u32_rtcclk_hz = HAL_RCCEx_GetPeriphCLKFreq(RCC_PERIPHCLK_RTC);
    if (u32_rtcclk_hz == 0U)
    {
        return 0U;                          // RTC has no clock -> cannot arm
    }

    u32_prl       = u32_rtc_prescaler(u32_rtcclk_hz);
    u32_period_ms = (uint32_t) (((uint64_t) (u32_prl + 1U) * 1000U) / u32_rtcclk_hz);

    // Time to the next counter increment: DIV counts down to 0, and CNT
    // increments on the RTCCLK edge after DIV = 0, i.e. DIV + 1 cycles from now.
    v_rtc_snapshot(&u32_cnt, &u32_div);
    u32_first_ms = (uint32_t) (((uint64_t) (u32_div + 1U) * 1000U) / u32_rtcclk_hz);

    // Too close to the next increment to be sure ALR is written before it
    // happens (the write itself takes a few RTCCLK cycles plus the RTOFF
    // handshakes)? Then plan from the increment after it instead. Without this,
    // a compare value that has already gone by would never match, and STOP
    // would never end.
    if ((u32_div + 1U) < (u32_rtcclk_hz / 500U))   // < 2 ms of RTCCLK cycles
    {
        u32_cnt      += 1U;
        u32_first_ms += u32_period_ms;
    }

    // MEASURED on the F103 (2026-11-29): ALRF is set on the counter increment
    // AFTER the one that makes CNT equal ALR -- i.e. the compare is evaluated
    // with CNT == ALR at a prescaler overflow. So ALR = CNT + (n - 1) fires on
    // the n-th increment from now, (n - 1) whole periods after the first one.
    // (Programming ALR = CNT + n woke exactly one period late.)
    u32_increments = 1U;
    if ((uint32_t) u16_duration_ms > u32_first_ms)
    {
        u32_increments += (((uint32_t) u16_duration_ms - u32_first_ms) + u32_period_ms - 1U)
                          / u32_period_ms;
    }
    u32_alarm = u32_cnt + (u32_increments - 1U);

    // Disarm while reprogramming, so a stale compare cannot fire mid-update.
    __HAL_RTC_ALARM_DISABLE_IT(&hrtc, RTC_IT_ALRA);

    // ALR is written in configuration mode, after any previous write completes.
    v_rtc_wait_write_done();
    __HAL_RTC_WRITEPROTECTION_DISABLE(&hrtc);       // CNF = 1
    RTC->ALRH = (u32_alarm >> 16) & 0xFFFFU;
    RTC->ALRL = u32_alarm & 0xFFFFU;
    __HAL_RTC_WRITEPROTECTION_ENABLE(&hrtc);        // CNF = 0: starts the write
    v_rtc_wait_write_done();

    // Clear anything latched from a previous alarm, at every stage: RTC flag,
    // EXTI line 17, and the NVIC. A pending IRQ makes the following WFI fall
    // straight through STOP without ever sleeping.
    __HAL_RTC_ALARM_CLEAR_FLAG(&hrtc, RTC_FLAG_ALRAF);
    __HAL_RTC_ALARM_EXTI_CLEAR_FLAG();
    HAL_NVIC_ClearPendingIRQ(RTC_Alarm_IRQn);

    // Route the alarm to the core: RTC alarm interrupt enable, EXTI line 17
    // rising edge as an interrupt, and its NVIC vector.
    __HAL_RTC_ALARM_ENABLE_IT(&hrtc, RTC_IT_ALRA);
    __HAL_RTC_ALARM_EXTI_ENABLE_IT();
    __HAL_RTC_ALARM_EXTI_ENABLE_RISING_EDGE();
    HAL_NVIC_SetPriority(RTC_Alarm_IRQn, 15U, 0U);
    HAL_NVIC_EnableIRQ(RTC_Alarm_IRQn);

    // Truthful elapsed time for the value actually programmed.
    return u32_first_ms + ((u32_increments - 1U) * u32_period_ms);
}

/******************************************************************************
 *
 ******************************************************************************/

// Disarm the alarm armed by u32_set_rtc_wakeup_timer(): its RTC interrupt
// enable, EXTI line 17 and NVIC vector, and any latched flags. The counter
// keeps running, and ALR is left as it was (inert with its interrupt off).
//
// Fire-and-forget companion to u32_set_rtc_wakeup_timer(): arm it before
// entering a low-power/STOP state, disarm it on exit. Safe to call even when
// the alarm is not currently armed.

void v_stop_rtc_wakeup_timer(void)
{
    if (HAL_RCCEx_GetPeriphCLKFreq(RCC_PERIPHCLK_RTC) == 0U)
    {
        return;
    }

    HAL_NVIC_DisableIRQ(RTC_Alarm_IRQn);
    __HAL_RTC_ALARM_DISABLE_IT(&hrtc, RTC_IT_ALRA);
    __HAL_RTC_ALARM_EXTI_DISABLE_IT();
    __HAL_RTC_ALARM_EXTI_DISABLE_RISING_EDGE();
    __HAL_RTC_ALARM_CLEAR_FLAG(&hrtc, RTC_FLAG_ALRAF);
    __HAL_RTC_ALARM_EXTI_CLEAR_FLAG();
    HAL_NVIC_ClearPendingIRQ(RTC_Alarm_IRQn);
}

/******************************************************************************
 *
 ******************************************************************************/

// Milliseconds elapsed in the present hour, from the RTC counter and the live
// prescaler divider. "Hour" means 3600 s of counter time, not a wall-clock hour
// (the F1 RTC has no calendar); it wraps to 0 every 3600 s, which is all the
// sleep-test arithmetic relies on.

uint32_t u32_get_rtc_hour_time(void)
{
    uint32_t u32_rtcclk_hz;
    uint32_t u32_prl;
    uint32_t u32_cnt;
    uint32_t u32_div;
    uint64_t u64_ticks;
    uint64_t u64_hour_ticks;

    u32_rtcclk_hz = HAL_RCCEx_GetPeriphCLKFreq(RCC_PERIPHCLK_RTC);
    if (u32_rtcclk_hz == 0U)
    {
        return 0U;
    }
    u32_prl = u32_rtc_prescaler(u32_rtcclk_hz);

    v_rtc_snapshot(&u32_cnt, &u32_div);

    // Elapsed time in RTCCLK cycles: whole counter periods plus the part of the
    // current one already counted off by DIV. Kept in cycles until the end so
    // the result is exact for any prescaler.
    u64_ticks      = ((uint64_t) u32_cnt * (u32_prl + 1U)) + (u32_prl - u32_div);
    u64_hour_ticks = (uint64_t) u32_rtcclk_hz * 3600U;

    return (uint32_t) (((u64_ticks % u64_hour_ticks) * 1000U) / u32_rtcclk_hz);
}
