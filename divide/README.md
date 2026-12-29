# 64-bit division by a constant

For [libhal-util#147](https://github.com/libhal/libhal-util/pull/147).
`hw_*.json` and `qemu.json` hold the raw results.

## Results

2026-12-12, one STM32F103C8, LLVM 23. Cycles for `i64` ÷ 10,000 with rounding,
at 72 MHz (8 MHz in brackets):

| Case | Divide at run time | `hal::divide` |
| --- | --- | --- |
| `-Os`, fits in 32 bits | 138 (113) | 80 (67) |
| `-Os`, larger | 1,107 (850) | 126 (107) |
| `-O2`, fits in 32 bits | 86 (80) | 52 (45) |
| `-O2`, larger | 94 (88) | 104 (90) |
