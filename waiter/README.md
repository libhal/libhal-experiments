# Waiting with a time limit

For [libhal#316](https://github.com/libhal/libhal/pull/316), which lets a driver
set a deadline for a whole wait, so that notifications can't extend it.

| File | Purpose |
| --- | --- |
| `wfi_waiter.cpp` | Board test of libhal-arm-mcu's waiter. A demo application |
| `freertos_main.cpp` | libhal-freertos's `v2/hardware_test/stm32f103c8/main.cpp` with checks for `now()` and `block_until()` added |
| `wake.cpp` | Looks for missed wake-ups between two threads on a computer |
| `race.cpp` | Looks for mixed replies in the RMD motor driver on a computer |

## Results

2026-12-30, one STM32F103C8 (SparkFun MicroMod), LLVM 23, no debugger connected.
`wfi_waiter.cpp` at 72 MHz:

| Check | Result |
| --- | --- |
| Cycle counter during 2 s of WFI sleep, `DBGMCU_CR` at 0 | 2,000,035 µs, compared to 2,000,041 µs on TIM1 and TIM4 |
| 10 ms deadline, no notifications | 10.029 ms |
| 10 ms deadline, a notification every 1 ms | 10.020 ms, 10 notifications |
| 10 ms deadline, a notification every 20 µs | 10.004 ms, 216 notifications |
| 10 ms deadline, a 3 ms sleep and a 2 ms wait in between | 10.028 ms |
| 2.5 s wait | 2.500034 s |
| 20,000 deadlines of 100 µs, with a notification near the end | 0 ended early, 0 false notifications |
| `now() + 10ms` | 1,070 cycles |
| `block_until()` with a notification already waiting | 47 cycles |

`freertos_main.cpp` at 8 MHz with FreeRTOS 11.3.3: every check passed, and
`now() + 10ms` took 817 cycles.

### What the test caught

`block_until()` spends several microseconds on converting times. An earlier
version also accepted a notification that arrived during that work, after the
deadline. With one every 20 µs, the loop was still going after 106 ms. The
waiter now only accepts one that was there when it was called.
