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
bool wait(u32 a, u32 mask, hal::time_duration limit, u32& ms)
{
  for (ms = 0; ms < limit / 1ms; ms++) {
    if ((reg(a) & mask) != 0) return true;
    hal::sleep_for(1ms);
  }
  return false;
}
bool start_count()
{
  u32 ms = 0;
  reg(crl) = reg(crl) & ~8U;
  bool ok = wait(crl, 8, 100ms, ms);
  ok = ok and wait(crl, 32, 100ms, ms);
  reg(crl) = reg(crl) | 16U;
  reg(prlh) = 0; reg(prll) = 0x7FFF; reg(cnth) = 0; reg(cntl) = 0;
  reg(crl) = reg(crl) & ~16U;
  return ok and wait(crl, 32, 100ms, ms);
}
void rate(char const* p_name)
{
  auto clock = resources::clock();
  bool const ok = start_count();
  auto ticks = [] {
    while (true) {
      u32 h = reg(cnth), l = reg(cntl), d = reg(divl);
      if (h == reg(cnth) and l == reg(cntl)) return ((((h << 16) | l) << 15) | (0x7FFF - d));
    }
  };
  auto a = ticks(); auto t0 = clock->uptime();
  hal::sleep_for(3s);
  auto b = ticks(); auto t1 = clock->uptime();
  std::printf("%s: started=%d ticks=%" PRIu32 " in %" PRIu32 " cpu cycles -> %" PRIu32 " mHz\n",
              p_name, ok, b - a, u32(t1 - t0), u32((std::uint64_t(b - a) * 72'000'000'000ULL) / (t1 - t0)));
}
void application()
{
  std::printf("\n--- boot: bdcr=%08" PRIx32 " dr1=%04" PRIx32 " cnt=%" PRIu32 "\n", reg(bdcr), reg(dr1), (reg(cnth) << 16) | reg(cntl));
  // Does a backup domain reset need the write protection off?
  reg(dr1) = 0xA5A5;
  reg(pwr) = reg(pwr) & ~0x100U; (void)reg(pwr);
  reg(bdcr) = reg(bdcr) | (1U << 16); reg(bdcr) = reg(bdcr) & ~(1U << 16);
  reg(pwr) = reg(pwr) | 0x100U; (void)reg(pwr);
  std::printf("locked backup reset: dr1 %04" PRIx32 " (a5a5 = ignored)\n", reg(dr1));

  configure(0 * Hz, true, f1::rtc_source::low_speed_internal);
  hal::sleep_for(10ms);
  std::printf("internal: bdcr=%08" PRIx32 " csr=%08" PRIx32 "\n", reg(bdcr), reg(csr));
  rate("internal");
  configure(8 * MHz, true, f1::rtc_source::high_speed_external_divided_by_128);
  std::printf("hse/128: bdcr=%08" PRIx32 "\n", reg(bdcr));
  configure(0 * Hz, true, f1::rtc_source::high_speed_external_divided_by_128);
  rate("hse/128");

  configure(32'768 * Hz, true, f1::rtc_source::low_speed_external);
  std::printf("crystal: bdcr=%08" PRIx32 "\n", reg(bdcr));
  u32 ms = 0;
  bool const ready = wait(bdcr, 2, 8s, ms);
  std::printf("crystal ready=%d after %" PRIu32 " ms bdcr=%08" PRIx32 "\n", ready, ms, reg(bdcr));
  if (ready) rate("crystal"); else { configure(0 * Hz, true, f1::rtc_source::low_speed_internal); rate("internal"); }

  // How CNT and DIV change around a rollover
  static std::array<std::array<u32, 3>, 40> log;
  auto clock = resources::clock();
  while (reg(divl) > 3) {}
  while (reg(divl) < 0x7000 and reg(divl) != 1) {}
  u32 last = ~0U; std::size_t n = 0;
  while (n < log.size()) {
    u32 const d = reg(divl), c = reg(cntl);
    u32 const key = (c << 16) | d;
    if (key != last) { log[n++] = { u32(clock->uptime()), c, d }; last = key; }
  }
  for (std::size_t i = 0; i < 12; i++)
    std::printf("t=%" PRIu32 " cnt=%" PRIu32 " div=%" PRIu32 "\n", log[i][0] - log[0][0], log[i][1], log[i][2]);
  std::printf("done\n");
  while (true) hal::sleep_for(1s);
}
