# STM32F1 SPI

For [libhal-arm-mcu#355](https://github.com/libhal/libhal-arm-mcu/pull/355).

| File | Purpose |
| --- | --- |
| `spitest.cpp` | Checks bytes, times transfers, and takes every DMA channel first |
| `micromod_order.cpp` | Checks which MicroMod drivers can be used together |

## Results

2026-12-29, one STM32F103C8 (SparkFun MicroMod, 72 MHz), LLVM 23.

| Driver | 1,500 bytes at 18 MHz | Wrong bytes, 1 to 1,500 bytes |
| --- | --- | --- |
| `dma_spi` | 680 µs | 0 |
| `polled_spi` | 1,816 µs | 0 |

- **Wire:** a logic analyzer decoded the bytes that were sent.
- **All DMA channels taken:** `dma_spi` throws `hal::device_or_resource_busy`
  and SPI1 can still be used.
