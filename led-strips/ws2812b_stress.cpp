module;

#include <cinttypes>
#include <cstdio>

module display_demos;

import std;

import hal;
import hal.util;
import hal.display;
import hal.arm_mcu.stm32f1;
import hal.arm_mcu.cortex_m;

namespace {
hal::u32 volatile& reg(hal::uptr p_address)
{
  return *reinterpret_cast<hal::u32 volatile*>(p_address);  // NOLINT
}

hal::u32 volatile interrupt_count = 0;

// Takes the CPU for 200 us out of every 500 us.
void busy_interrupt()
{
  reg(0x4000'0010) = 0;  // TIM2_SR
  interrupt_count = interrupt_count + 1;
  auto const start = reg(0xE000'1004);  // DWT_CYCCNT
  while (reg(0xE000'1004) - start < 14'400U) {
    continue;
  }
}
}  // namespace

// Sends 5 updates by DMA (first LED red), then 5 by polling (first LED blue),
// while an interrupt keeps taking the CPU.
void application()
{
  using namespace std::chrono_literals;
  using hal::display::rgb888;
  using hal::display::ws2812b;

  static std::array<hal::byte, 32> receive_buffer{};
  static hal::stm32f1::usart console(hal::stm32f1::peripheral::usart1,
                                     receive_buffer);
  auto clock = resources::clock();
  std::ignore = clock;
  auto spi = resources::spi_bus();
  ws2812b strip(spi);

  static std::array<ws2812b::pixel, 60> pixels{};
  for (unsigned i = 1; i < pixels.size(); i++) {
    pixels[i] = rgb888{ .red = static_cast<hal::byte>((i * 4U) + 1U),
                        .green = static_cast<hal::byte>(255U - i),
                        .blue = static_cast<hal::byte>(i ^ 0x5AU) };
  }

  reg(0x4002'101C) = reg(0x4002'101C) | 1U;  // RCC_APB1ENR: TIM2
  reg(0x4000'0028) = 71;                     // TIM2_PSC: 1 MHz
  reg(0x4000'002C) = 499;                    // TIM2_ARR: 500 us
  hal::cortex_m::enable_interrupt(hal::stm32f1::irq::tim2, busy_interrupt);
  hal::cortex_m::interrupt_priority(hal::stm32f1::irq::tim2, { .priority = 0 });
  reg(0x4000'000C) = 1;  // TIM2_DIER
  reg(0x4000'0000) = 1;  // TIM2_CR1

  std::uint32_t updates = 0;
  while (true) {
    pixels[0] = rgb888{ .red = 255 };
    for (int i = 0; i < 5; i++) {
      strip.write(pixels);
      hal::sleep_for(10ms);
    }
    {
      // While another driver holds the channel, the SPI bus polls.
      auto const held = hal::stm32f1::dma_channel::try_claim(
        hal::stm32f1::dma_request::spi1_tx);
      pixels[0] = rgb888{ .blue = 255 };
      for (int i = 0; i < 5; i++) {
        strip.write(pixels);
        hal::sleep_for(10ms);
      }
    }
    updates += 10;
    std::array<char, 64> text{};
    auto const length = std::snprintf(text.data(),
                                      text.size(),
                                      "updates %" PRIu32 " interrupts %" PRIu32
                                      "\n",
                                      updates,
                                      interrupt_count);
    hal::write(console,
               std::string_view(text.data(), static_cast<std::size_t>(length)));
  }
}
