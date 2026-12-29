# STM32F1 real-time clock

For [libhal-arm-mcu#356](https://github.com/libhal/libhal-arm-mcu/pull/356) and
[libhal-arm-mcu#358](https://github.com/libhal/libhal-arm-mcu/pull/358).

| File | Purpose |
| --- | --- |
| `registers.cpp` | Starts each clock source and prints the RTC and backup registers |
| `crystal.cpp`, `crystal.py` | Compare the 32.768 kHz crystal and the CPU clock with the computer's clock |
| `stress.cpp` | Reads `rtc_clock` as fast as possible and looks for backward steps |
| `emulator_cases.cpp`, `rtc_emulate.py` | Run `configure_clocks()` in Unicorn with a model of the registers |

## Results

2026-12-29, one STM32F103C8 (SparkFun MicroMod, 72 MHz), LLVM 23.

| Clock source | Reads | Time | Backward steps | Largest step |
| --- | --- | --- | --- | --- |
| 32.768 kHz crystal | 9,841,634 | 20 s | 0 | 1 tick |
| Internal oscillator | 1,970,774 | 4 s | 0 | 1 tick |
| Main crystal / 128 | 1,966,667 | 4 s | 0 | 1 tick |

- **Internal oscillator:** 38.3 kHz. RM0008 gives 40 kHz as the typical value.
- **32.768 kHz crystal:** starts in 0.7 to 0.8 s. Measured at 32,774 Hz over
  37 s, which is within the error of timing it over a serial port.
- **Main crystal:** the CPU ran at 72.237 MHz, about 0.3% fast.
- **`RCC_BDCR`:** ignores every write, a backup domain reset included, until
  `PWR_CR.DBP` is set.
- **`RTC_CNT`:** goes up one tick after `RTC_DIV` reloads.
