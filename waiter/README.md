# Waiting with a time limit

For [libhal#316](https://github.com/libhal/libhal/pull/316), which lets a driver
start a time limit once, so that notifications can't extend it.

| File | Purpose |
| --- | --- |
| `wfi_waiter.cpp` | Board test of libhal-arm-mcu's waiter. A demo application |
| `freertos_main.cpp` | libhal-freertos's `v2/hardware_test/stm32f103c8/main.cpp` with checks for `start_timeout()` and `block_until()` added |
| `wake.cpp` | Looks for missed wake-ups between two threads on a computer |
| `race.cpp` | Looks for mixed replies in the RMD motor driver on a computer |

## Results

2026-12-29, one STM32F103C8 (SparkFun MicroMod), LLVM 23. `wfi_waiter.cpp` at
72 MHz:

| Check | Result |
| --- | --- |
| 10 ms limit, no notifications | 10.016 ms |
| 10 ms limit, a notification every 1 ms | 10.016 ms, 10 notifications |
| `block_for(10ms)` in a loop, a notification every 1 ms | Never timed out. Stopped by the test after 50 ms |
| 10 ms limit with a 3 ms sleep in between | 13.045 ms, because the limit starts over |
| 20,000 limits of 100 µs, with a notification near the end | 0 ended early, 0 false notifications |

`freertos_main.cpp` at 8 MHz with FreeRTOS 11.3.3: every check passed.
