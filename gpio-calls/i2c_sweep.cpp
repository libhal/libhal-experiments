// Scratch benchmark for libhal/libhal-util#148: bit-bang I2C at settings from
// 100 kHz to past the pin-call limit. Each setting sends 10 writes to 0x55
// (nothing answers, so START, address, NACK, STOP), 300 µs apart, then waits
// 3 ms. Prints the median DWT cycles per write on USART1. Not part of the repo.
module arm_mcu_demos;

import std;

import hal;
import hal.util;
import hal.arm_mcu.stm32f1;

namespace {
auto* const cyccnt = reinterpret_cast<hal::u32 volatile*>(0xE000'1004);

void spin_cycles(hal::u32 p_cycles)
{
  hal::u32 const start = *cyccnt;
  while ((*cyccnt - start) < p_cycles) {
    asm volatile("" ::: "memory");
  }
}

void print(std::string_view p_text)
{
  hal::write(*resources::console(), p_text);
}

void print_number(hal::u64 p_value)
{
  std::array<char, 24> text{};
  auto* end = std::to_chars(text.data(), text.data() + text.size(), p_value).ptr;
  print({ text.data(), end });
}
}  // namespace

void application()
{
  using namespace mp_units::si::unit_symbols;
  auto clock = resources::clock();  // DWT counter, enables CYCCNT
  hal::stm32f1::output_pin scl({ .port = 'B', .pin = 6 });
  hal::stm32f1::output_pin sda({ .port = 'B', .pin = 7 });
  hal::u32 const cpu_hz = static_cast<hal::u32>(
    clock->frequency().numerical_value_in(hal::hertz::unit));

  constexpr std::array<hal::u32, 7> rates_khz{ 100, 130, 150, 170, 200, 400, 10'000 };
  std::array<hal::byte, 1> const data{ 0xA5 };

  while (true) {
    print("--- start, cpu hz=");
    print_number(cpu_hz);
    print("\n");
    for (auto const rate : rates_khz) {
      hal::bit_bang_i2c i2c(scl, sda, clock, { .clock_rate = rate * kHz });
      std::array<hal::u32, 10> cycles{};
      for (auto& sample : cycles) {
        hal::u32 const start = *cyccnt;
        try {
          hal::write(i2c, 0x55, { data });
        } catch (hal::no_such_device const&) {
        }
        sample = *cyccnt - start;
        spin_cycles(cpu_hz / 1'000'000 * 300);
      }
      std::ranges::sort(cycles);
      print_number(rate);
      print(" kHz,");
      print_number(cycles[cycles.size() / 2]);
      print("\n");
      spin_cycles(cpu_hz / 1'000 * 3);
    }
    print("--- end\n");
    spin_cycles(cpu_hz / 1'000 * 300);
  }
}
