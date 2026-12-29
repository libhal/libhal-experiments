module;
#include <cinttypes>
module arm_mcu_demos;
import std;
import hal;
import hal.util;
import hal.arm_mcu;
constexpr auto Hz = mp_units::si::hertz; constexpr auto MHz = mp_units::si::mega<mp_units::si::hertz>;
using namespace std::chrono_literals;
namespace f1 = hal::stm32f1;
using hal::u32;
auto reg(u32 a) -> u32 volatile& { return *reinterpret_cast<u32 volatile*>(a); }
constexpr u32 bdcr = 0x40021020, csr = 0x40021024, pwr = 0x40007000, dr1 = 0x40006C04;
constexpr u32 crl = 0x40002804, prlh = 0x40002808, prll = 0x4000280C,
              divl = 0x40002814, cnth = 0x40002818, cntl = 0x4000281C;
void configure(hal::hertz p_crystal, bool p_enable, f1::rtc_source p_source)
{
  f1::configure_clocks(f1::clock_tree{
    .high_speed_external = 8 * MHz,
    .low_speed_external = p_crystal,
    .pll = { .enable = true, .source = f1::pll_source::high_speed_external,
             .multiply = f1::pll_multiply::multiply_by_9 },
    .system_clock = f1::system_clock_select::pll,
    .rtc = { .enable = p_enable, .source = p_source },
    .ahb = { .apb1 = { .divider = f1::apb_divider::divide_by_2 },
             .apb2 = { .adc = { .divider = f1::adc_divider::divide_by_6 } } },
  });
}
void stress(char const* p_name, f1::rtc_clock& rtc_ref, hal::time_duration p_time)
{
  hal::steady_clock& rtc = rtc_ref;
  auto cpu = resources::clock();
  auto const hz = rtc.frequency().numerical_value_in(hal::hertz::unit);
  std::uint64_t const first = rtc.uptime(), start = cpu->uptime();
  std::uint64_t last = first, reads = 0, back = 0, biggest = 0;
  std::uint64_t const cycles = std::uint64_t(72'000) * std::uint64_t(p_time / 1ms);
  while (cpu->uptime() - start < cycles) {
    auto const now = rtc.uptime();
    if (now < last) back++; else if (now - last > biggest) biggest = now - last;
    last = now; reads++;
  }
  std::uint64_t const t = cpu->uptime() - start;
  std::printf("%s: first=%" PRIu64 " reads=%" PRIu64 " backward=%" PRIu64 " biggest step=%" PRIu64
    " ticks, says %" PRIu32 " Hz, measured %" PRIu32 " mHz\n", p_name, first, reads, back, biggest,
    u32(hz), u32((last - first) * 72'000'000'000ULL / t));
}
template<class F> void expect_throw(char const* p_name, F f)
{
  try { f(); std::printf("%s: no throw\n", p_name); }
  catch (hal::timed_out const&) { std::printf("%s: timed_out\n", p_name); }
  catch (hal::operation_not_supported const&) { std::printf("%s: operation_not_supported\n", p_name); }
  catch (hal::device_or_resource_busy const&) { std::printf("%s: device_or_resource_busy\n", p_name); }
}
void application()
{
  hal::sleep_for(20ms);
  auto crystal = [] { configure(32'768 * Hz, true, f1::rtc_source::low_speed_external); };
  configure(0 * Hz, false, f1::rtc_source::no_clock);
  expect_throw("rtc off", [] { f1::rtc_clock c; });
  crystal(); reg(bdcr) = reg(bdcr) & ~1U; hal::sleep_for(5ms);
  expect_throw("no crystal", [] { f1::rtc_clock c(100ms); });
  crystal();
  auto cpu = resources::clock();
  auto t0 = cpu->uptime();
  { f1::rtc_clock c; std::printf("started in %" PRIu32 " ms\n", u32((cpu->uptime() - t0) / 72'000));
    expect_throw("second clock", [] { f1::rtc_clock d; });
    stress("crystal", c, 20s); }
  for (int i = 0; i < 20; i++) { f1::rtc_clock c; auto v = c.uptime(); if (v > 200) std::printf("late start %" PRIu32 "\n", u32(v)); }
  { configure(0 * Hz, true, f1::rtc_source::low_speed_internal); f1::rtc_clock c; stress("internal", c, 4s); }
  { configure(0 * Hz, true, f1::rtc_source::high_speed_external_divided_by_128); f1::rtc_clock c; stress("hse/128", c, 4s); }
  std::printf("done\n");
  while (true) hal::sleep_for(1s);
}
