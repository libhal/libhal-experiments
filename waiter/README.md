# Waiting with a time limit

For [libhal#316](https://github.com/libhal/libhal/pull/316), which lets a driver
set a deadline for a whole wait, so that notifications can't extend it.

| File | Purpose |
| --- | --- |
| `wfi_waiter.cpp` | Board test of libhal-arm-mcu's waiter. A demo application |
| `now_cost.cpp` | What `now()` and the waits cost, part by part, and with two cheaper conversions. A demo application |
| `conversions_qemu.cpp` | Counts the instructions of the old and new conversions in QEMU, with the harness in `../divide`. `fast.hpp` is a copy of `divide_by_u32()` from libhal-util |
| `freertos_main.cpp` | libhal-freertos's `v2/hardware_test/stm32f103c8/main.cpp` with checks for `now()` and `block_until()` added |
| `wake.cpp` | Looks for missed wake-ups between two threads on a computer |
| `race.cpp` | Looks for mixed replies in the RMD motor driver on a computer |

## Results

2026-12-30, one STM32F103C8 (SparkFun MicroMod), LLVM 23, no debugger connected.
`wfi_waiter.cpp` at 72 MHz:

| Check | Result |
| --- | --- |
| Cycle counter during 2 s of WFI sleep, `DBGMCU_CR` at 0 | 2,000,021 µs, compared to 2,000,027 µs on TIM1 and TIM4 |
| 10 ms deadline, no notifications | 10.017 ms |
| 10 ms deadline, a notification every 1 ms | 10.007 ms, 10 notifications |
| 10 ms deadline, a notification every 20 µs | 10.007 ms, 500 notifications |
| 10 ms deadline, a 3 ms sleep and a 2 ms wait in between | 10.017 ms |
| 2.5 s wait | 2.500020 s |
| 20,000 deadlines of 100 µs, with a notification near the end | 0 ended early, 0 false notifications |
| `now() + 10ms` | 122 cycles |
| `block_until()` with a notification already waiting | 45 cycles |

`freertos_main.cpp` at 8 MHz with FreeRTOS 11.3.3: every check passed, and
`now() + 10ms` took 87 cycles.

### What the test caught

`block_until()` spends several microseconds on converting times. An earlier
version also accepted a notification that arrived during that work, after the
deadline. With one every 20 µs, the loop was still going after 106 ms. The
waiter now only accepts one that was there when it was called.

### What `now()` costs

`now_cost.cpp`, 2026-12-30, same board at 72 MHz, `-Os`. All numbers are CPU
cycles, the lowest of 50 runs. A clock with an offset stands in for a long
uptime, and its extra virtual call is part of the `now()` numbers.

`now()` converts the clock's cycles to nanoseconds with two 64-bit divisions.
The Cortex-M3 has no instruction for those, and compiler-rt's function finds one
bit of the result at a time, so its cost depends on the numbers.

| Uptime | `hal::duration_from_cycles()` | With 32-bit divide instructions | With a multiplier worked out once |
| --- | --- | --- | --- |
| 10 s | 984 | 249 | 88 |
| 2 min | 1,220 | 313 | 93 |
| 1 day | 1,456 | 318 | 93 |
| 1 year | 1,690 | 320 | 98 |

Working out the multiplier takes 342 cycles. Reading the clock takes 41 for
`uptime()` and 29 for `frequency()`.

Whole waits, with the waiter that converts the deadline to cycles and the time
left back to nanoseconds, and with candidates that only compare times:

| After 1 day | Current | 32-bit divides | Multiplier |
| --- | --- | --- | --- |
| `now() + 10ms` | 1,639 | 452 | 203 |
| `block_until()` with a deadline that has passed | 1,639 | 532 | 287 |
| `block_for(1us)`, which includes the 72 cycles of the wait | 3,275 | 984 | 487 |
| `block_for(100us)`, cycles past the 100 µs | 1,971 | 1,627 | 1,383 |

- With the multiplier, 20,000 waits of up to 200 µs had none that ended early.
- Starting the timer for 100 µs takes 865 cycles, 641 of them in
  `hal::cycles_per()`. That is most of what is left in the last row.

### After the change

The waiter in [libhal-arm-mcu#362](https://github.com/libhal/libhal-arm-mcu/pull/362)
now uses the multiplier, and libhal-util's conversions have a faster division.
"Current" above is the version before both. Same board and settings, after 1 day,
with TIM2 and the clock with an offset:

| Call | Before | New waiter | New waiter and libhal-util |
| --- | --- | --- | --- |
| `now() + 10ms` | 1,639 | 161 | 161 |
| `block_until()` with a deadline that has passed | 1,639 | 282 | 282 |
| `block_for(1us)` | 3,275 | 440 | 440 |
| `block_for(100us)`, cycles past the 100 µs | 1,971 | 1,359 | 878 |
| `hal::duration_from_cycles()` | 1,456 | 1,458 | 364 |
| `hal::cycles_per()` | 1,434 | 1,430 | 195 |

With SysTick and no offset, `now() + 10ms` went from 1,120 to 123 cycles.

Instructions in QEMU for a day's worth at 48 MHz, before and after:

| Function | Cortex-M0 | Cortex-M3 |
| --- | --- | --- |
| `duration_from_cycles()` | 1,809 and 714 | 830 and 155 |
| `cycles_per()` | 1,698 and 466 | 774 and 79 |
