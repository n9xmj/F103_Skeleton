/******************************************************************************
 * uart_stream_target_f103.c
 *
 * Application-owned UART inventory for uart_stream, specific to the STM32F103.
 *
 * FILE-NAMING CONVENTION: target-specific sources carry a _<part> suffix. This
 * file is the ONLY per-part piece uart_stream needs -- porting to another STM32
 * means dropping in uart_stream_target_<newpart>.c (a different vector map) and
 * deleting this one. The register surface is per FAMILY, not per part, and
 * ships with the module (App/uart_stream/uart_stream_family_f1.h).
 *
 * WEAK HANDLES -- how one file serves every F103 build:
 *
 *   The handle symbols below are declared __attribute__((weak)). For a UART
 *   this build actually provisions in CubeMX, usart.c defines the handle
 *   strongly and &huartN resolves to the real object. For a UART this build
 *   does NOT provision, the weak reference resolves to NULL at link time -- no
 *   link error. So this same table drops into any F103 project unchanged;
 *   entries for absent UARTs are simply NULL and inert.
 *
 *   Why NULL entries need no guard: the table is walked only by
 *   b_uart_stream_lookup_irqn(), which compares each entry against a
 *   caller-validated, non-NULL handle -- a NULL entry can never match, so it is
 *   skipped without a check. x_uart_stream_init() also rejects a NULL handle up
 *   front, so a NULL entry can never be bound.
 *
 *   __attribute__((weak)) is a GCC idiom (arm-none-eabi-gcc / CubeIDE). A Keil
 *   or IAR port swaps it for that toolchain's __weak.
 *
 *   Do NOT #include "usart.h" here: its non-weak extern for a provisioned
 *   handle would collide with the weak declaration in this translation unit.
 *   The weak decls stand alone; the strong definitions in usart.c satisfy them
 *   at link time.
 *
 * The STM32F103 gives every USART its own NVIC vector -- none are shared:
 *
 *   USART1_IRQn                 USART1   (APB2 / PCLK2)
 *   USART2_IRQn                 USART2   (APB1 / PCLK1)
 *   USART3_IRQn                 USART3   (APB1 / PCLK1; not on 36-pin parts)
 *
 * UART4/UART5 exist only on high-density F103s (F103xC/D/E), so they are
 * listed conditionally.
 ******************************************************************************/

#include "uart_stream.h"   /* -> uart_stream_config.h -> the family header:
                            * UART_HandleTypeDef, IRQn_Type */

/* Weak handle references -- see header comment. A UART this build does not
 * provision resolves to NULL at link time rather than failing the link. */
extern UART_HandleTypeDef huart1   __attribute__((weak));
extern UART_HandleTypeDef huart2   __attribute__((weak));
extern UART_HandleTypeDef huart3   __attribute__((weak));
#if defined(UART4)
extern UART_HandleTypeDef huart4   __attribute__((weak));
#endif
#if defined(UART5)
extern UART_HandleTypeDef huart5   __attribute__((weak));
#endif

const uart_stream_target_t g_x_uart_stream_target[] =
{
    { &huart1,   USART1_IRQn },
    { &huart2,   USART2_IRQn },     /* console / HIL backdoor */
    { &huart3,   USART3_IRQn },
#if defined(UART4)
    { &huart4,   UART4_IRQn  },
#endif
#if defined(UART5)
    { &huart5,   UART5_IRQn  },
#endif
};

const uint8_t g_u8_uart_stream_target_count =
    (uint8_t) (sizeof(g_x_uart_stream_target) / sizeof(g_x_uart_stream_target[0]));
