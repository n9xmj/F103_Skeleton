# Automation console — F103_Skeleton op reference

This project's ops for the automation console. For the protocol itself (getting a session,
frame grammar, builtins, the host driver) see [`acon-protocol.md`](acon-protocol.md). The
live `L` command is the authoritative list; if this page and the board disagree, the board is
right.

## Wire settings

**USART2** on PA2/PA3, wired to the ST-Link V2's virtual COM port, **921600 8N1**, shared
with the console debug menu. Config values are the template defaults
(`App/Inc/automation_console_config.h`).

## Ops

Every numeric is **hex**, in both directions.

| Op | Syntax | Reply | Notes |
|---|---|---|---|
| `@` | `@[,<a>,<b>,...]` | `=@,<a>,<b>,...` | Example op: echoes the arguments back as CSV. |
| `$` | `$<text>` | `=$<text>` | Example op: echoes the raw line. |
| `B` | `B[,<ms>]` | `=B,P<ms>,T<ticks>` | KEY/LED demo blink period: the time between LED toggles. With no argument, reads it; with one, sets it. `<ms>` is a whole number of 10 ms ticks, `A`–`9F6` (10–2550 ms), or **`0` to stop the blink and turn the LED off**. `P` is the period in ms, `T` the same in ticks. Errors: `ARG` (unparseable), `RNG` (not a whole tick, or over 2550 ms). Present only when `DEV_CONFIG_LED_BLINK_DEMO` is on. |

`B` examples:

```
B        =B,P1F4,T32      500 ms (the reset default)
B,FA     =B,PFA,T19       set 250 ms
B,0      =B,P0,T0         blink off, LED off
B,5      !B,RNG           5 ms is not a whole tick
```

A period set with `B` lasts until the next KEY press, which steps through KEY's own
500 / 250 / 100 ms list from wherever KEY last was. A press also restarts a blink that `B,0`
stopped.

## Domain error codes

None. Only the generic codes in [`acon-protocol.md`](acon-protocol.md) are used.
