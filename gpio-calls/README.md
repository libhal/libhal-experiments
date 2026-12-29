# Cost of a GPIO access

## Results

2026-12-12, one STM32F103C8, LLVM 23, `-Os`. Cycles at 72 MHz (8 MHz in
brackets):

| Access | Cycles |
| --- | --- |
| Write the register | 1.9 (2.0) |
| Read the register | 7.8 (7.9) |
| Driver code, inlined | 7.9 (8.0) |
| Driver code, direct call | 29.5 (24.0) |
| `output_pin::level(bool)`, virtual | 33.5 (26.0) |

At its highest rate, bit-bang SPI takes 395 cycles per bit at 72 MHz.
