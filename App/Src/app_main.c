/******************************************************************************
 * Application MAIN
 *
 * Generic, non-application-specific skeleton:
 *   - startup banner
 *   - NVM parameter pool (nvmparams)
 *   - job queue + dispatcher (v_process_next_job)
 *   - 10 ms periodic-interrupt service
 *   - console debug menu
 *
 * Add application code on top of this base; nothing here is tied to a
 * particular product.
 ******************************************************************************/

/*============================================================================
 * INCLUDES
 *==========================================================================*/

#include <string.h>                 /* memcmp/memcpy/memset -- pool label check */

#include "device_config.h"          /* stdint/stdio, main.h, platform.h, globals.h */
#include "tim.h"                     /* PERIODIC_INT_TIMER_HANDLE (htim4) */
#include "utils.h"
#include "jobs.h"
#include "nvmparams.h"
#include "debug_menu.h"
#include "stdio_retarget.h"          /* v_stdio_retarget_attach_stream */
#include "uart_stream.h"             /* x_uart_stream_init -- console bind */
#include "led_blink.h"               /* KEY/LED blink demo; stubs when disabled */

/*============================================================================
 * STARTUP BANNER
 *==========================================================================*/

void v_print_startup_banner(void)
{
    if (x_reset_source.x_reset_type == RESET_TYPE_UNKNOWN)
    {
        x_get_reset_source();
    }

    v_newline();
    v_repeat_char('*', -64);
    RPRINTF("Product             : " PRODUCT_NAME "\r\n"
            "Firmware version    : " FIRMWARE_VERSION "\r\n"
            "Platform/board rev  : " PLATFORM_NAME "\r\n"
            "Build config        : " BUILD_CONFIG "\r\n"
            "Build date          : " __DATE__ "\r\n"
            "Build time          : " __TIME__ "\r\n"
            "\r\n"
            "Reset source        : [%02X] #%u-%s\r\n",
            x_reset_source.u8_reset_flags,
            x_reset_source.x_reset_type,
            pc_reset_source_description(x_reset_source.x_reset_type)
           );
    v_repeat_char('*', -64);
    v_newline();
}

/*============================================================================
 * NVM PARAMETER POOL
 *==========================================================================*/

uint32_t u32_test_param_1;

/* The application's parameter pool. Owned here, exported via globals.h --
 * nvmparams no longer pre-declares a pool of its own. */
nvm_pool_t g_x_nvm_param;

/*----------------------------------------------------------------------------
 * Pool configuration.
 *
 * const, so it lives in flash: nvmparams never writes to it and does not
 * retain the pointer once init returns -- it copies what it needs.
 *
 * The base address comes from the linker script rather than from a buffer
 * declared with __attribute__((section(".nvmdata"))). See the NVM_FLASH region
 * and the .nvmdata section in STM32F103C8TX_FLASH.ld.
 *--------------------------------------------------------------------------*/

extern uint32_t _nvm_start;         /* provided by the linker script */

static const nvm_pool_config_t x_nvm_param_config =
{
    /* Stored in the pool header, and CHECKED at init -- see
     * u8_nvm_label_matches() below. nvmparams itself never decides on it; the
     * application does. Set NVM_POOL_LABEL in device_config.h, which is also
     * where the reasoning lives. */
    .p_c_label       = NVM_POOL_LABEL,

    /* Storage driver. Swap these two for another example, or your own. */
    .pfn_read        = x_nvm_drv_stm_flash_read,
    .pfn_write       = x_nvm_drv_stm_flash_write,

    /* Where the pool lives. For a SPI or file backend this same field would be
     * a byte offset rather than an address. */
    .ux_base_address = (uintptr_t) &_nvm_start,

    /* Must be a multiple of 4 and at least NVM_POOL_SIZE_MIN. */
    .u32_size        = NVM_POOL_SIZE_DEFAULT,

    /* The device's erase granularity -- one 1 KB page on the STM32F103C8. Inert
     * until wear levelling exists, but it documents the hardware. */
    .u32_alloc_unit  = FLASH_PAGE_SIZE,

    /* Not used here -- shown for reference. Each defaults to 0/NULL, and each
     * zero value means the feature is simply off. */
//  .pfn_crc         = NULL,                        /* signature-only validation */
//  .p_v_ram_buffer  = NULL,                        /* allocate the pool internally */
//  .p_v_context     = NULL,                        /* nothing to pass to the driver */
//  .u8_wear_blocks  = 0,                           /* no wear levelling */
//  .x_init_policy   = NVM_INIT_FORMAT_IF_BLANK,    /* format blank, refuse corrupt */
};

_Static_assert(sizeof(NVM_POOL_LABEL) - 1U <= NVM_LABEL_MAX_LENGTH,
               "NVM_POOL_LABEL does not fit the pool header's label field");

/*
 * Does this pool carry OUR label?
 *
 * nvmparams treats the label as informational and never decides on it, so
 * provenance is the application's job. Nothing else can do it: a foreign pool
 * is perfectly VALID -- right signature, self-consistent contents -- so neither
 * the init policy nor a CRC can tell it apart from ours. Only the label can.
 *
 * Compares the whole field, not a prefix: the label is written with strncpy()
 * bounded by the field width, which zero-fills the tail, so a full-field
 * compare is well defined and rejects a label that merely shares a prefix. A
 * garbage or truncated label fails it too, which is what we want.
 *
 * Takes the pool explicitly rather than assuming "the" pool -- nvmparams
 * manages several across several devices.
 */
static uint8_t u8_nvm_label_matches(const nvm_pool_t *p_x_pool,
                                    const char *p_c_expected)
{
    const nvm_header_t *p_x_header;
    char   c_expected[NVM_LABEL_MAX_LENGTH];
    size_t sz_len;

    if ((p_x_pool == NULL) || (p_x_pool->p_v_data == NULL))
    {
        return 1U;              /* nothing to judge -- do not destroy anything */
    }

    sz_len = strlen(p_c_expected);
    if (sz_len > NVM_LABEL_MAX_LENGTH)
    {
        sz_len = NVM_LABEL_MAX_LENGTH;
    }

    memset(c_expected, 0, sizeof(c_expected));
    memcpy(c_expected, p_c_expected, sz_len);

    p_x_header = (const nvm_header_t *) p_x_pool->p_v_data;

    return (memcmp(p_x_header->c_label, c_expected, NVM_LABEL_MAX_LENGTH) == 0)
           ? 1U : 0U;
}

/*
 * Wipe a pool whose label says it is not ours, and rebuild it from defaults.
 *
 * A foreign pool is explicitly not worth preserving. Blanking the media to 0xFF
 * and re-initialising makes the second init see blank media and format it with
 * our label. Release before re-init because this pool allocates its RAM buffer
 * internally; re-initialising over a live handle would leak the first one.
 */
static void v_nvm_reclaim_foreign_pool(void)
{
    LOGCT(LOG_NVM, "pool label is not \"%s\" -- foreign pool, wiping", NVM_POOL_LABEL);

    memset(g_x_nvm_param.p_v_data, 0xFF, g_x_nvm_param.u32_size);
    x_nvm_write(&g_x_nvm_param);

    x_nvm_pool_release(&g_x_nvm_param);
    (void) x_nvm_pool_init(&g_x_nvm_param, &x_nvm_param_config);
}

void v_param_init(void)
{
    /* Test against NVM_ERROR_NONE, never "< 0" and never against a list of
     * known codes: a driver may return a positive device-specific value.
     * POOL_FORMATTED means the media was blank and nothing was lost;
     * POOL_REFORMATTED would mean data was destroyed. */
    (void) x_nvm_pool_init(&g_x_nvm_param, &x_nvm_param_config);

    /* Provenance check, before ANY x_nvm_get(). A pool that is valid but was
     * written by another project on this board would otherwise be read as ours,
     * silently supplying that project's values for our IDs. */
    if (!u8_nvm_label_matches(&g_x_nvm_param, NVM_POOL_LABEL))
    {
        v_nvm_reclaim_foreign_pool();
    }

    /* Nobody has set a project-specific label yet. Say so loudly rather than
     * relying on the adopter having read a comment: while the placeholder is in
     * place this pool is indistinguishable from any other unadopted clone's,
     * which is exactly the collision the check exists to prevent. */
    if (strcmp(NVM_POOL_LABEL, NVM_POOL_LABEL_UNSET) == 0)
    {
        LOGCT(LOG_NVM, "NVM pool label is still \"%s\" -- set NVM_POOL_LABEL "
                       "in device_config.h", NVM_POOL_LABEL_UNSET);
    }

    /* Example persistent parameter. Replace / extend for real use. */
    u32_test_param_1 = 0xDEAD;
    x_nvm_create(&g_x_nvm_param, NVM_PARAM_TEST_1,
                 sizeof(u32_test_param_1),
                 &u32_test_param_1);
    x_nvm_get(&g_x_nvm_param, NVM_PARAM_TEST_1, &u32_test_param_1);

    x_nvm_commit(&g_x_nvm_param);
}

/*============================================================================
 * HARDWARE / SUBSYSTEM INIT
 *==========================================================================*/

/*==========================================================================
 * ADDING A UART TO THIS BUILD  (read before you add an x_uart_stream_init call)
 *
 *   1. Enable the UART in CubeMX (pins, baud, NVIC interrupt) and regenerate.
 *   2. Add an x_uart_stream_init(&huartN, ...) call in v_uart_streams_init()
 *      below, and route whatever consumes it.
 *   3. *** FOOTGUN *** CubeMX has just generated a virgin ISR for that UART in
 *      Core/Src/stm32f1xx_it.c. You MUST paste the service hook into its USER
 *      CODE block, or HAL will service the UART and kill RX on the first ORE.
 *      Exact 2-line snippet + the reason for the trailing return: see
 *      uart_stream.h, "Integrating into a new target", step 3. The USART2
 *      vector is already hooked as the worked example.
 *
 *   The F103 gives every UART its own vector (none shared), so EVERY new UART
 *   needs its own hook:
 *      USART1_IRQn -> USART1      USART2_IRQn -> USART2      USART3_IRQn -> USART3
 *
 *   The target table (uart_stream_target_f103.c) already lists them all via
 *   weak symbols, so it needs no edit -- an unprovisioned UART is simply NULL.
 *   Wiring a new UART is therefore: CubeMX + an init call here + the it.c hook.
 *==========================================================================*/

/*
 * Bind the console UART to uart_stream and move stdio onto its interrupt-driven
 * rings. Until this runs, stdio uses a blocking HAL fallback, so the start-up
 * banner (printed earlier) still reaches the terminal. After it, HAL is locked
 * out of the console UART -- the handle is marked busy, and the vector in
 * stm32f1xx_it.c routes to uart_stream.
 *
 * Ring buffers are allocated here (NULL storage pointers): a bind-time,
 * application-lifetime allocation, not a repeated alloc/free that fragments.
 *
 * This is the single place UARTs get bound to uart_stream -- see the note above
 * when adding another.
 */
static void v_uart_streams_init(void)
{
    uart_stream_h_t h_console;

    h_console = x_uart_stream_init(&DEBUG_UART_HANDLE,
                                   DEV_CONFIG_CONSOLE_RX_BUF_SIZE, NULL,
                                   DEV_CONFIG_CONSOLE_TX_BUF_SIZE, NULL);

    if (h_console == UART_STREAM_HANDLE_INVALID)
    {
        /* Stay on the HAL fallback; the console keeps working, just polled. */
        printf("WARNING: console uart_stream bind failed - stdio stays on HAL\r\n");
        return;
    }

    v_stdio_retarget_attach_stream(h_console);

    /* Add further x_uart_stream_init() calls for additional UARTs here. */
}

void v_hardware_init(void)
{
    v_delay_us_init();              /* DWT cycle counter for v_delay_us() */
    v_param_init();
    v_uart_streams_init();
    HAL_TIM_Base_Start_IT(&PERIODIC_INT_TIMER_HANDLE);
}

/*============================================================================
 * PERIODIC (10 ms) INTERRUPT SERVICE
 *==========================================================================*/

#define PERIODIC_TEST_INTERVAL_MS       1000

static void v_periodic_int_test(void)
{
    static uint16_t u16_count;

    u16_count += PERIODIC_TIMER_INTERVAL_MS;
    if (u16_count >= PERIODIC_TEST_INTERVAL_MS)
    {
        u16_count -= PERIODIC_TEST_INTERVAL_MS;
        v_job_add(NULL, JOB_PERIODIC);
    }
}

static void v_timer_update(void)
{
    /* NVM auto-commit check. Both calls are no-ops while nothing needs
     * committing, so neither needs an outer guard. The timer measures time
     * since the LAST change, not the first, so a pool under continuous
     * modification defers indefinitely -- deliberate, and the reason to call
     * x_nvm_commit() directly where a write must happen regardless, such as
     * before power-down. */
    v_nvm_commit_timer_tick(&g_x_nvm_param, PERIODIC_TIMER_INTERVAL_MS);

    if (b_nvm_commit_time_elapsed(&g_x_nvm_param, DEV_CONFIG_NVM_COMMIT_DELAY_MS))
    {
        v_job_add(NULL, JOB_NVM_COMMIT);
    }
}

/* Overrides the weak HAL stub; called on the periodic timer update event. */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim == &PERIODIC_INT_TIMER_HANDLE)
    {
        v_periodic_int_test();
        v_timer_update();
        v_led_blink_tick();
    }
}

/*============================================================================
 * JOB DISPATCHER
 *==========================================================================*/

void v_process_next_job(void)
{
    uint8_t u8_job_available;
    job_t x_job;

    u8_job_available = u8_job_get(NULL, &x_job);
    if (! u8_job_available)
    {
        return;
    }

    LOGCT(LOG_JOBS, "Next job: #%u", x_job.u8_id);

    switch (x_job.u8_id)
    {
        case JOB_NONE:
            break;

        case JOB_NVM_COMMIT:
            x_nvm_commit(&g_x_nvm_param);
            break;

        case JOB_PERIODIC:
//            LOGCT(LOG_SYSTEM, "Periodic: %u mS", PERIODIC_TEST_INTERVAL_MS);
            break;

        case JOB_LED_BLINK:
            v_led_blink_toggle();
            break;

        case JOB_EXTI_REPORT:
            v_led_blink_report(x_job.u16_param2);
            break;

        case JOB_QUEUE_OVERFLOW:
            LOGC(LOG_SYSTEM, LOGC_WARNING,
                 "Job queue overflow, %u job(s) lost", x_job.u8_param1);
            break;

        default:
            break;
    }
}

/*============================================================================
 * MAIN POLLING TASK / ENTRY
 *==========================================================================*/

/*
 * Everything that must be polled continuously runs here. app_main() calls it
 * from a never-terminating loop; blocking operations may also call it to keep
 * the system responsive while they wait (see i_getline() in utils.c).
 */
void v_app_polling_task(void)
{
    KICK_WATCHDOG();
    v_debug_menu_service();
    v_process_next_job();
}

NEVER_RETURNS void app_main(void)
{
    v_job_queue_init(NULL, NULL, 0);

    v_print_startup_banner();
    v_hardware_init();
    v_debug_menu_init();

    while (1)
    {
        v_app_polling_task();
    }
}
