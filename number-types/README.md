# Number types for sensor math

`hw72.json`, `hw8.json`, `qemu.json` and `size.json` hold the raw results.

## Results

2026-12-09, one STM32F103C8 at 72 MHz, LLVM 23, `-Os`. Cycles per sample:

| Work | `i32` | `i64` | `float` |
| --- | --- | --- | --- |
| Power | 12 | 32 | 58 |
| Squares | 10 | 22 | 117 |
| Integrate | 10 | 23.5 | 127 |
| Average | 9.4 | 17.6 | 69 |
| To RPM | 16 | 24 | 58 |
| Calibrate, Q16 | 19 | 31 | 123 |

The chip has no floating point unit, so `float` runs in software.
