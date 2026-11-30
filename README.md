# F103_Skeleton

A minimal, **application-agnostic firmware skeleton** for the STM32F103C8
("Blue Pill" class board: 64 KB flash, 20 KB RAM, Cortex-M3). Meant to be
copied as the starting point for a new F1-class project — strip nothing, just
add your code on top.

Ported from [G0B1_Skeleton](https://github.com/n9xmj/G0B1_Skeleton), which is
the canonical home of the portable modules under `App/` (`uart_stream`,
`logging`, `menusystem`, `automation_console`, `nvmparams`, `event_queue`) and
of their design docs. Those directories are vendored here unchanged.

## What's in it

- **Startup banner** with reset-source reporting (`app_main.c`).
- **NVM parameter pool** — flash-backed key/value store with auto-commit
  (`nvmparams`, initialized in `v_param_init`), in the last 1 KB flash page.
- **Job queue + dispatcher** — `v_process_next_job`, fed from ISRs/timers.
- **Periodic-interrupt service** — 10 ms tick on **TIM4** driving a 1 s demo
  job and the NVM auto-commit timer.
- **KEY/LED blink demo** (`led_blink.c`, `exti.c`) — each press of KEY steps the
  LED toggle period 500 → 250 → 100 ms: an EXTI, a periodic-timer service and
  a job working together. The automation console's `B` op reads or sets the
  period, and `B,0` turns the blink off (see `Docs/acon-reference.md`).
  `DEV_CONFIG_LED_BLINK_DEMO` in `device_config.h` removes all of it.
- **Console debug menu** on the `menusystem` framework; extend
  `x_debug_top_menu` in `debug_menu.c`.
- **Automation console** (`automation_console`) — the machine-facing command
  protocol on the same UART; see `Docs/acon-protocol.md` (protocol),
  `Docs/acon-reference.md` (this project's ops) and `scripts/hil/acon.py`.
- **Interrupt-driven console UART** (`uart_stream`) with stdio retargeted onto
  it (`stdio_retarget.c`).

## Adopting this skeleton — change these first

- **Give the NVM pool a project-specific label.** `NVM_POOL_LABEL` in
  `device_config.h` ships as `"UNNAMED"` — a deliberate placeholder. Every project
  that can be loaded onto the same board needs a *different* one. Setting it to
  `PRODUCT_NAME` is a reasonable choice, since a fork then inherits a distinct
  label for free.

  **The check is already wired up.** `v_param_init()` compares the stored label
  against `NVM_POOL_LABEL` after pool init and before any `x_nvm_get()`; a pool
  that does not match is wiped and rebuilt from defaults. While the placeholder is
  still in place it also logs a warning at boot, so an unadopted clone says so
  rather than waiting to be noticed.

  Why it matters: the `.nvmdata` section is `NOLOAD`, so the pool survives
  reflashing. On a shared board this firmware would otherwise be handed a pool
  written by another project — valid signature, self-consistent, entirely foreign
  IDs. Neither the signature nor a CRC detects that. Only the label carries
  provenance.

## Layout

| Path | Purpose |
|---|---|
| `App/` | Product code — where your work goes |
| `Core/` | CubeMX-generated startup, clocks, peripheral init |
| `Drivers/` | STM32F1xx HAL + CMSIS |
| `scripts/` | Headless build / flash helpers, `hil/acon.py` host driver |

## Board resources (kept in `App/Inc/platform.h`)

- Clocks: 8 MHz HSE → PLL ×9 → **72 MHz** (APB1 36 MHz); 32.768 kHz **LSE**
  clocks the RTC.
- `DEBUG_UART_HANDLE` = **USART2** on **PA2/PA3** (wired to the ST-Link V2's
  VCP) — console + automation console, **921600 8N1**.
- `PERIODIC_INT_TIMER_HANDLE` = **TIM4** — 10 ms periodic tick, NVIC priority
  12. EXTI0 (KEY) is at 14, below it, so a press never interrupts the tick;
  USART2 is at 8, SysTick at 0, the RTC alarm (set in `utils.c`) at 15.
- **`v_delay_us()` uses the DWT cycle counter** — no timer is reserved for it.
- **RTC:** the F1's counter + alarm RTC (no wakeup timer, no calendar). The
  debug menu's STOP-mode sleep test wakes on the RTC alarm via EXTI line 17;
  its vector handler is hand-written in `stm32f1xx_it.c` (USER CODE 1).
- KEY on **PA0** (EXTI0, both edges, pull-down; active high), LED on **PB2**.
  The F1 HAL has one EXTI callback for both edges, so `exti.c` reads the pin
  to tell them apart.
- SWD on PA13/PA14 (JTAG pins released).

If you retarget these in CubeMX, update the handles in `platform.h`.

## Build

```
scripts\build.ps1            # Debug (default, clean build)
scripts\build.ps1 Release
```

Headless STM32CubeIDE build (locates `stm32cubeidec.exe` automatically);
artifacts land in `Debug\` / `Release\`. Or just open the project in
STM32CubeIDE and build normally.

## Flash

```
scripts\flash.ps1            # flashes Debug\F103_Skeleton.elf
scripts\flash.ps1 --list     # list connected ST-Link probes
```

Targets the ST-Link serial in `scripts\bench.defaults.json`. On another
bench, drop a gitignored `scripts\bench.defaults.local.json` overriding
`stlink_sn` / `com_port` / `baud`.

## Note: float printf/scanf is OFF

To keep the image small, newlib-nano float `printf`/`scanf` is disabled
(no `%f`/`%g`) — it pulls in ~24 KB of double-to-string and soft-float math,
which is more than a third of this part's flash. Keep integers and use
fixed-point scaling instead.
