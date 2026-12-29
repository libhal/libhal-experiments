module;
#include <cinttypes>
module arm_mcu_demos;
import std;
import hal;
import hal.util;
import hal.arm_mcu;

using hal::u16;
using hal::u32;
using block = std::span<u16>;
namespace {
u32 volatile& reg(u32 a) { return *reinterpret_cast<u32 volatile*>(a); }
std::array<u16, 3000> buffer{};
void spin(u32 p_cycles)
{
  u32 const start = reg(0xE000'1004);
  while (reg(0xE000'1004) - start < p_cycles) { }
}
}  // namespace

void application()
{
  using namespace std::chrono_literals;
  auto console = resources::console();
  auto clock = resources::clock();
  static hal::no_op_lock lock;
  static hal::stm32f1::adc adc1(hal::stm32f1::peripheral::adc1, *clock, lock);
  static hal::stm32f1::adc::stream stream(adc1, hal::stm32f1::adc_pins::pb1, 10'000 * hal::hertz::unit);
  static hal::stm32f1::adc::channel channel(adc1, hal::stm32f1::adc_pins::pb0);
  hal::sleep_for(300ms);
  hal::write(*console, "START\n");

  // PB0 and PB1 pulled up through outputs: full scale
  reg(0x4001'0C00) = (reg(0x4001'0C00) & ~0xFFU) | 0x33U;
  reg(0x4001'0C10) = 3U;
  stream.read(std::span(buffer).first(8));
  hal::print<96>(*console, "full scale: stream %04x channel %04x\n", buffer[7], channel.read());
  reg(0x4001'0C10) = 3U << 16U;
  stream.read(std::span(buffer).first(8));
  hal::print<96>(*console, "zero: stream %04x channel %04x\n", buffer[7], channel.read());

  // The most cycles the lambda can use per block before a block is late
  for (u32 const ticks : { 720U, 192U, 96U }) {
    stream.rate((72'000'000U / ticks) * hal::hertz::unit);
    for (u32 const size : { 100U, 500U, 1500U }) {
      u32 const period = size * ticks;
      u32 low = 0;
      u32 high = period;
      while (high - low > 8) {
        u32 const middle = (low + high) / 2;
        bool ok = true;
        u32 given = 0;
        try {
          stream.read_blocks([&](block filled) -> block {
            if (not filled.empty()) spin(middle);
            if (given == 100) return {};
            return std::span(buffer).subspan((given++ % 2U) * size, size);
          });
        } catch (hal::io_error const&) { ok = false; }
        if (ok) low = middle; else high = middle;
      }
      hal::print<160>(*console, "ticks %3" PRIu32 " size %4" PRIu32 ": block %6" PRIu32 " cycles, lambda can use %6" PRIu32 ", driver %6" PRIu32 "\n", ticks, size, period, low, period - low);
    }
  }

  // The gap between two reads
  stream.rate(750'000 * hal::hertz::unit);
  for (u32 const size : { 1U, 100U, 1000U, 3000U }) {
    u32 const start = reg(0xE000'1004);
    stream.read(std::span(buffer).first(size));
    u32 const took = reg(0xE000'1004) - start;
    hal::print<96>(*console, "read %4" PRIu32 ": gap %6" PRIu32 " cycles\n", size, took - ((size - 1) * 96U));
  }
  hal::write(*console, "DONE\n");
  while (true) hal::sleep_for(1s);
}
