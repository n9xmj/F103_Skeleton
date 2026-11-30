# `uart_stream` — adoption guide

Interrupt-driven, non-blocking UART TX/RX on ring buffers, driven by a register-level ISR
rather than the HAL's. Built for an always-on streaming console: bursty ANSI redraws, log
floods, and a host that can talk faster than the main loop polls.

This file is **how to drop the module into a project**. For *why* it is shaped this way,
see [`portable-apis-strategy.md`](../../Docs/planning/portable-apis-strategy.md).

---

## Files

| File | Owner | Notes |
|---|---|---|
| `uart_stream.c` / `.h` | **vendored** | The driver. |
| `queue.c` / `.h` | **vendored** | The ring buffers. Pure C, ships inside the module. |
| `uart_stream_family_g0.h` / `_g4.h` / `_wl.h` / `_f1.h` | **vendored** | USART register surface + kernel-clock map, one per STM32 family. Selected automatically. |
| `uart_stream_usart_fifo.h` | **vendored** | Shared register surface of the FIFO-capable USART IP; included by the G0, G4 and WL family headers, never selected directly. |
| `uart_stream_config_template.h` | **vendored** | Copy → adopter's `uart_stream_config.h`. |
| `App/Inc/uart_stream_config.h` | **adopter** | Family HAL header + knobs. **Required.** |
| `App/Src/uart_stream_target_<part>.c` | **adopter** | Handle→vector table. **Required.** |
| *your own family header* | **adopter** | Only for a family with no shipped header — see below. |

Copy `App/uart_stream/` verbatim; every file in it is byte-identical across every project
using it, whatever the family.

## Supported families, and the family header

`uart_stream.c` selects its register surface in this order:

1. **`UART_STREAM_FAMILY_HEADER`**, if `uart_stream_config.h` defines it — a quoted file
   name, e.g. `#define UART_STREAM_FAMILY_HEADER "uart_stream_family_c0.h"`, for a header
   you supply. Checked first, so it can also override a supported family.
2. **The CMSIS family macro** that ST's series header defines: `STM32G0` → `_g0.h`,
   `STM32G4` → `_g4.h`, `STM32WL` → `_wl.h`, `STM32F1` → `_f1.h`.
3. Otherwise **`#error`**. There is deliberately no silent default: a wrong register map
   compiles and then fails at run time.

A family header must satisfy the **CONTRACT** listed at the selector in `uart_stream.c`
(status/data register accessors, five status/enable bit names, LPUART and OVER8 tests, and
three small functions: clear errors, clear TC, kernel clock). An incomplete one is caught by
an `#error` too. To write one: a FIFO-IP family (C0, L4+, L5, U5, H5, H7, WB) copies
`_g4.h` and edits only the clock map; a legacy-IP family (F2, F4, L1) starts from `_f1.h`.
Once it works, add it to the module and the selector, and it ships for everyone.

## Adopting it, in five steps

1. Copy `App/uart_stream/` in and put it on the include path.
2. Copy `uart_stream_config_template.h` → `App/Inc/uart_stream_config.h`. **Change the
   family HAL header** — that is the one mandatory edit on a different part. (Supported
   families need nothing more; others also need `UART_STREAM_FAMILY_HEADER`, above.)
3. Write `App/Src/uart_stream_target_<part>.c` (see below). Name it for the MCU.
4. Hook the NVIC vectors in the CubeMX-generated `*_it.c`.
5. Bind at run time with `x_uart_stream_init()`, then route stdio through the TX/RX calls.

## Configuration

| Knob | Default | What it does |
|---|---|---|
| *family header* | `stm32g0xx_hal.h` | The HAL header for your series. Supplies `UART_HandleTypeDef`, `USART_TypeDef`, `IRQn_Type`, the `HAL_*` calls, and the CMSIS intrinsics `queue.c` uses. |
| `UART_STREAM_MAX_INSTANCES` | 6 | Simultaneously bound UARTs. |
| `UART_STREAM_FLUSH_DRAIN_TIMEOUT_MS` | 50 | Outer bound on draining the TX ring. |
| `UART_STREAM_FLUSH_TC_TIMEOUT_MS` | 2 | **Floor**, not the bound — see below. |
| `UART_STREAM_TX_BLOCK_TIMEOUT_MS` | 100 | Default deadline for blocking TX. |

### What a real config looks like

```c
/* App/Inc/uart_stream_config.h */
#include "main.h"           /* -> stm32g0xx_hal.h; see the indexer gotcha below */

#define UART_STREAM_MAX_INSTANCES           6
#define UART_STREAM_FLUSH_DRAIN_TIMEOUT_MS  50U
#define UART_STREAM_FLUSH_TC_TIMEOUT_MS     2U
#define UART_STREAM_TX_BLOCK_TIMEOUT_MS     100U
```

That is the entire file. On a G4 the include becomes `"stm32g4xx_hal.h"` (or that
project's `main.h`); on an F1, `"stm32f1xx_hal.h"`. On a supported family nothing else
changes — the module picks its own family header from the HAL include.

## The target table

The module does not know your part. You tell it which UARTs exist and which NVIC vector
each sits on:

```c
#include "uart_stream.h"        /* NOT "usart.h" — see gotchas */

extern UART_HandleTypeDef huart1   __attribute__((weak));
extern UART_HandleTypeDef huart2   __attribute__((weak));
extern UART_HandleTypeDef hlpuart2 __attribute__((weak));

const uart_stream_target_t g_x_uart_stream_target[] =
{
    { &huart1,   USART1_IRQn         },
    { &huart2,   USART2_LPUART2_IRQn },   /* vectors may be shared */
    { &hlpuart2, USART2_LPUART2_IRQn },
};
const uint8_t g_u8_uart_stream_target_count =
    (uint8_t) (sizeof(g_x_uart_stream_target) / sizeof(g_x_uart_stream_target[0]));
```

**Weak handles are what let one file serve every build of that part.** A UART CubeMX
provisioned resolves to the real object; one it did not resolves to NULL at link time with
no error, and a NULL entry can never match a validated handle, so it is inert without a
guard.

**Listing a UART is not claiming it.** The table is read from exactly one place — the
handle→vector lookup inside `x_uart_stream_init()`, for the single handle being bound. An
entry you never bind is never matched, never NVIC-enabled, never touched. That is what
makes it safe to list UARTs the HAL drives with DMA, which LED_Strip does deliberately.

## IRQ wiring

One `b_uart_stream_service_uart()` call per UART on that vector, in the **upper** USER CODE
block, then `return`:

```c
void USART2_LPUART2_IRQHandler(void)
{
  /* USER CODE BEGIN USART2_LPUART2_IRQn 0 */
  b_uart_stream_service_uart(&huart2);
  b_uart_stream_service_uart(&hlpuart2);
  return;
  /* USER CODE END USART2_LPUART2_IRQn 0 */
  HAL_UART_IRQHandler(&huart2);
  ...
```

The `return` bypasses the generated `HAL_UART_IRQHandler()` list, which **must not** run for
a bound UART. Unbound UARTs still reach the HAL, because the service call forwards to it
internally.

On a part where every UART has its own vector (STM32G4), there is nothing to chain — one
call, no `return` subtlety beyond the same pattern.

## Using it

```c
/* Rings are caller-owned. 1 KB each is a reasonable console default: the RX ring
 * must hold a whole command line, and the TX ring converts blocking time into
 * queued time for the largest burst you emit (a menu redraw, an ANSI repaint). */
static uint8_t s_au8_rx[1024];
static uint8_t s_au8_tx[1024];
static uart_stream_h_t s_h_console;

void v_console_init(void)
{
    s_h_console = x_uart_stream_init(&huart2,
                                     (uint16_t) sizeof(s_au8_rx), s_au8_rx,
                                     (uint16_t) sizeof(s_au8_tx), s_au8_tx);
    if (s_h_console == UART_STREAM_HANDLE_INVALID)
    {
        /* Not in the target table, already bound, or the pool is full. */
        Error_Handler();
    }
}
```

Then: `b_uart_stream_tx_byte()`, `b_uart_stream_tx_byte_blocking()`,
`u16_uart_stream_tx_multi{,_blocking}()`, `i16_uart_stream_rx_byte()` (returns `-1` when
empty), `u16_uart_stream_rx_multi()`, `v_uart_stream_tx_flush{,_timeout}()`,
`u32_uart_stream_{get,set}_baud()`, plus queue-depth, error-count and ISR-service-count
accessors.

## Port

**No port source.** Everything the module needs from the application is either a macro in
`uart_stream_config.h` or the target table above.

## Gotchas worth knowing before they cost you time

**The F1 clears errors as a side effect of reading.** On the legacy USART IP, ORE/FE/NE/PE
clear on "read SR, then read DR" — which is exactly what the RX drain does. The service
routine therefore accumulates the error bits from every status read it makes, not just the
last one, or the F1 would under-count. (On the FIFO IP the flags are sticky until written to
`ICR`, so the accumulation changes nothing there.)

**USART1 is on APB2 on the F1.** Its kernel clock is PCLK2, not PCLK1 like the rest. The F1
family header handles it; it matters only to the baud getter/setter.

**Do NOT `#include "usart.h"` in the target file.** Its non-strong extern for a provisioned
handle collides with the weak declaration in that translation unit. The weak decls stand
alone; `usart.c`'s strong definitions satisfy them at link time.

**Never call `HAL_UART_*` on a bound UART.** Binding sets `gState`/`RxState` to
`HAL_UART_STATE_BUSY` precisely so such calls fail fast with `HAL_BUSY` rather than fight
this driver for the data register.

**One producer, one consumer, per queue.** TX may be written from exactly one context; RX
read from exactly one. The lock-free reasoning depends on it.

**`UART_STREAM_FLUSH_TC_TIMEOUT_MS` is a floor, not the bound.** Once the ring drains, the
wait for hardware TC is computed per flush from the rate actually in effect (12 bit-times +
2 ms). Do not raise it for slow instances — that is already handled, down to 1200 baud and
below. A fixed constant is wrong at both ends: 2 ms is ~184 character times at 921600, but
*shorter than one character* below about 4800.

**The baud setter is unguarded by design.** No TX drain, no RX flush. `BRR` must not change
mid-character, so call `v_uart_stream_tx_flush_timeout()` first if you care — and discard
the RX ring afterwards, since bytes received at the old rate are framing garbage. It returns
the rate actually achieved, which is not what you asked for: `BRR` is an integer divisor, so
at 64 MHz a requested 921600 lands on 927536 (+0.64%).

**CubeIDE indexer trap — measured, not theoretical.** Writing the family header directly
(`#include "stm32g0xx_hal.h"`) in a config header under `App/Inc` takes CDT from 3
unresolved inclusions / 0.13% unresolved names to 21 / 2.1% — thousands of phantom errors in
the Problems view against an image that compiles byte-identical. A `USE_HAL_DRIVER` guard
does **not** rescue it, because a real translation unit defines that macro. Write
`#include "main.h"` instead; it contains nothing but that same include and CDT has already
resolved it in `main.c`'s context. The *template* keeps the family header because it states
the real dependency, guarded, since as an orphan header it would otherwise poison the index
by itself.

**Not every UART has a FIFO.** On the STM32G0B1 only USART1/2/3 and LPUART1/2 do; USART4/5/6
do not, and they lose bytes above roughly 403200 baud when the main loop cannot drain fast
enough. That is a hardware property, not a driver bug — size your rings and your rate
accordingly.
