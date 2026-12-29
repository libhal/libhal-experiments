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

// TIM1 CH3N on PB1, p_period ticks of 72 MHz, half duty
void square_wave(u32 p_period)
{
  reg(0x4002'1018) = reg(0x4002'1018) | (1U << 11U) | (1U << 3U) | 1U;
  reg(0x4001'0004) = (reg(0x4001'0004) & ~0xC0U) | 0x40U;
  u32 const tim1 = 0x4001'2C00;
  reg(tim1) = 0;
  u32 const prescaler = (p_period + 65'535U) / 65'536U;
  reg(tim1 + 0x28) = prescaler - 1U;
  reg(tim1 + 0x2C) = (p_period / prescaler) - 1U;
  reg(tim1 + 0x3C) = (p_period / prescaler) / 2U;
  reg(tim1 + 0x1C) = 0b110U << 4U;
  reg(tim1 + 0x20) = 1U << 10U;
  reg(tim1 + 0x44) = 1U << 15U;
  reg(tim1 + 0x14) = 1;
  reg(tim1) = 1;
  reg(0x4001'0C00) = (reg(0x4001'0C00) & ~0xF0U) | 0xB0U;
}
// Follows the wave across blocks: every half wave must be 50 samples
struct follower
{
  u32 run = 0; bool level = false; u32 edges = 0; u32 wrong = 0; int shift = 0; int worst = 0;
  void take(block b)
  {
    for (auto const s : b) {
      bool const now = s > 0x8000;
      if (now == level) { run++; continue; }
      if (edges > 0) {
        shift += static_cast<int>(run) - 50;
        worst = std::max(worst, std::abs(shift));
        if (run != 50) wrong++;
      }
      edges++; run = 1; level = now;
    }
  }
};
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
  auto hz = [](hal::hertz h) { return h.numerical_value_in(hal::hertz::unit); };
  hal::sleep_for(300ms);
  hal::print<160>(*console, "START ctor rate %" PRIu32 "\n", hz(stream.rate()));
  try {
    static hal::stm32f1::adc::stream second(adc1, hal::stm32f1::adc_pins::pa0, 10 * hal::hertz::unit);
    hal::write(*console, "second stream: NO THROW\n");
  } catch (hal::device_or_resource_busy const&) { hal::write(*console, "second stream: busy, ok\n"); }
  stream.read({});
  hal::write(*console, "empty read ok\n");

  // One block at each rate
  for (u32 request : { 8000U, 44100U, 48000U, 100000U, 400000U, 600000U, 5000000U }) {
    stream.rate(request * hal::hertz::unit);
    u32 const ticks = (reg(0x4000'0428) + 1U) * (reg(0x4000'042C) + 1U);
    square_wave(ticks * 100);
    hal::sleep_for(5ms);
    auto const start = clock->uptime();
    stream.read(buffer);
    auto const took = static_cast<u32>(clock->uptime() - start);
    follower f; f.take(buffer);
    hal::print<160>(*console, "read %7" PRIu32 " -> %7" PRIu32 " took %" PRIu32 " ideal %" PRIu32 " edges %" PRIu32 " wrong %" PRIu32 " shift %d\n",
        request, hz(stream.rate()), took, 3000U * ticks, f.edges, f.wrong, f.worst);
  }

  // Two blocks taking turns, checked while the other fills
  struct setup { u32 ticks; u32 size; u32 blocks; };
  for (auto const s : { setup{ 9000, 64, 300 }, setup{ 3600, 500, 400 }, setup{ 1500, 1000, 400 }, setup{ 720, 500, 2000 }, setup{ 360, 500, 4000 },
                        setup{ 300, 1500, 2000 }, setup{ 240, 1500, 2000 }, setup{ 204, 1500, 2000 }, setup{ 198, 1500, 2000 }, setup{ 192, 1500, 2000 }, setup{ 186, 1500, 2000 }, setup{ 180, 1500, 2000 },
                        setup{ 168, 1500, 2000 }, setup{ 156, 1500, 2000 }, setup{ 144, 1500, 2000 }, setup{ 132, 1500, 2000 }, setup{ 120, 1500, 2000 }, setup{ 108, 1500, 2000 }, setup{ 96, 1500, 2000 } }) {
    stream.rate((72'000'000U / s.ticks) * hal::hertz::unit);
    u32 const ticks = (reg(0x4000'0428) + 1U) * (reg(0x4000'042C) + 1U);
    square_wave(ticks * 100);
    hal::sleep_for(2ms);
    follower f; u32 given = 0; u32 back = 0; u32 empty = 0;
    bool const check = ticks >= 300;
    char const* result = "ok";
    auto const start = clock->uptime();
    try {
      stream.read_blocks([&](block filled) -> block {
        if (filled.empty()) { empty++; } else { back++; if (check or back < 3) f.take(filled); }
        if (given == s.blocks) return {};
        return std::span(buffer).subspan((given++ % 2U) * s.size, s.size);
      });
    } catch (hal::io_error const&) { result = "io_error"; }
    auto const took = static_cast<u32>((clock->uptime() - start) / 1000U);
    hal::print<200>(*console, "blocks period %" PRIu32 " size %" PRIu32 ": %s back %" PRIu32 "/%" PRIu32 " empty %" PRIu32 " edges %" PRIu32 " wrong %" PRIu32 " shift %d kticks %" PRIu32 " ideal %" PRIu32 "\n",
        ticks, s.size, result, back, s.blocks, empty, f.edges, f.wrong, f.worst, took, static_cast<u32>((hal::u64{ s.blocks } * s.size * ticks) / 1000U));
  }

  stream.rate(10'000 * hal::hertz::unit);  // 100 samples = 10 ms
  auto const b0 = std::span(buffer).subspan(0, 100);
  auto const b1 = std::span(buffer).subspan(100, 100);
  auto run = [&](char const* name, auto&& next) {
    char const* result = "returned";
    try { stream.read_blocks(next); }
    catch (hal::io_error const&) { result = "io_error"; }
    catch (hal::device_or_resource_busy const&) { result = "busy"; }
    catch (hal::not_connected const&) { result = "not_connected"; }
    hal::print<160>(*console, "%s: %s\n", name, result);
  };
  { int n = 0; run("late block (want io_error)", [&](block) -> block { n++; if (n == 3) hal::sleep_for(50ms); return (n % 2) ? b0 : b1; }); }
  { int n = 0; u32 back = 0; run("slow, then ends (want returned)", [&](block f) -> block { n++; back += f.size(); if (n == 3) { hal::sleep_for(50ms); return {}; } if (n > 3) return {}; return (n % 2) ? b0 : b1; });
    hal::print<160>(*console, "  samples passed back %" PRIu32 " (want 200)\n", back); }
  { int n = 0; u32 back = 0; run("returns a block after ending (want returned)", [&](block f) -> block { n++; back += f.size(); if (n == 2) return {}; return b0; });
    hal::print<160>(*console, "  calls %d samples %" PRIu32 " (want 3, 100)\n", n, back); }
  { int n = 0; run("slow second block (want returned)", [&](block) -> block { n++; if (n == 2) { hal::sleep_for(50ms); return b1; } if (n > 2) return {}; return b0; }); }
  run("rate() in the first call (want busy)", [&](block) -> block { stream.rate(5 * hal::hertz::unit); return {}; });
  { int n = 0; run("rate() mid-stream (want busy)", [&](block) -> block { n++; if (n == 4) stream.rate(5 * hal::hertz::unit); return (n % 2) ? b0 : b1; }); }
  { int n = 0; u32 r = 0; run("reading rate() mid-stream (want returned)", [&](block) -> block { n++; r = hz(stream.rate()); if (n == 4) return {}; return (n % 2) ? b0 : b1; });
    hal::print<160>(*console, "  rate %" PRIu32 "\n", r); }
  { int n = 0; run("nested read (want busy)", [&](block) -> block { n++; if (n == 4) stream.read(b0); return (n % 2) ? b0 : b1; }); }
  { int n = 0; run("channel read mid-stream (want busy)", [&](block) -> block { n++; if (n == 4) (void)channel.read(); return (n % 2) ? b0 : b1; }); }
  { int n = 0; run("lambda throws (want not_connected)", [&](block) -> block { n++; if (n == 4) throw hal::not_connected(nullptr); return (n % 2) ? b0 : b1; }); }
  { int n = 0; run("caught busy, carries on (want returned)", [&](block) -> block { n++; if (n == 4) { try { stream.rate(5 * hal::hertz::unit); } catch (hal::device_or_resource_busy const&) {} } if (n == 10) return {}; return (n % 2) ? b0 : b1; }); }
  hal::print<160>(*console, "rate after all that %" PRIu32 " (want 10000)\n", hz(stream.rate()));

  // PB0 high, PB1 low: neither read may return the other pin's level
  reg(0x4001'0C00) = (reg(0x4001'0C00) & ~0xFFU) | 0x33U;
  reg(0x4001'0C10) = 1U | (1U << 17U);
  for (u32 request : { 1000U, 8000U, 47619U, 285714U, 750000U }) {
    stream.rate(request * hal::hertz::unit);
    u16 channel_lowest = 0xFFFF; u16 stream_highest = 0;
    for (u32 trial = 0; trial < 500; trial++) {
      auto const part = std::span(buffer).first(1 + (trial % 3));
      stream.read(part);
      stream_highest = std::max(stream_highest, std::ranges::max(part));
      channel_lowest = std::min(channel_lowest, channel.read());
      channel_lowest = std::min(channel_lowest, channel.read());
    }
    hal::print<160>(*console, "mix at %7" PRIu32 ": channel lowest %04x stream highest %04x\n", request, channel_lowest, stream_highest);
  }
  hal::write(*console, "DONE\n");
  while (true) hal::sleep_for(1s);
}
