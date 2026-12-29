// Scratch self-test, not committed: drives PA6/PA7 as GPIO outputs in
// quadrature and checks the encoder's count.
module;

#include <chrono>
#include <cinttypes>
#include <cstdint>

module arm_mcu_demos;

import hal;
import hal.util;
import hal.arm_mcu.stm32f1;
import hal.arm_mcu.cortex_m;

namespace {
struct gpio_reg
{
  std::uint32_t volatile crl;
  std::uint32_t volatile crh;
  std::uint32_t volatile idr;
  std::uint32_t volatile odr;
  std::uint32_t volatile bsrr;
  std::uint32_t volatile brr;
};
// NOLINTNEXTLINE
auto* const gpioa = reinterpret_cast<gpio_reg*>(0x4001'0800);

int phase = 0;  // 0..3 : (A,B) = 00, 10, 11, 01

void apply()
{
  constexpr std::uint32_t a = 1U << 6U;
  constexpr std::uint32_t b = 1U << 7U;
  std::uint32_t set = 0;
  std::uint32_t reset = 0;
  bool const a_high = (phase == 1) or (phase == 2);
  bool const b_high = (phase == 2) or (phase == 3);
  (a_high ? set : reset) |= a;
  (b_high ? set : reset) |= b;
  gpioa->bsrr = set | (reset << 16U);
  for (int volatile i = 0; i < 20; i = i + 1) {
  }
}

void step(std::int64_t p_steps)
{
  while (p_steps > 0) {
    phase = (phase + 1) & 3;
    apply();
    p_steps--;
  }
  while (p_steps < 0) {
    phase = (phase + 3) & 3;
    apply();
    p_steps++;
  }
}
}  // namespace

void application()
{
  using namespace std::chrono_literals;
  auto console = resources::console();
  hal::write(*console, "QE selftest\n");

  hal::stm32f1::quadrature_encoder encoder(hal::stm32f1::peripheral::timer3,
                                           1.0f);
  // Take over PA6/PA7 as push-pull outputs, 2 MHz: MODE = 0b10, CNF = 0b00
  gpioa->bsrr = (1U << 22U) | (1U << 23U);
  gpioa->crl = (gpioa->crl & 0x00FF'FFFFU) | 0x2200'0000U;
  hal::sleep_for(10ms);

  std::int64_t expected = 0;
  int failures = 0;
  auto check = [&](char const* p_name) {
    auto const got = encoder.count();
    auto const milli = static_cast<std::int32_t>(
      encoder.read().numerical_value_in(mp_units::angular::revolution) *
      1000.0f);
    bool const ok = got == expected;
    failures += ok ? 0 : 1;
    hal::print<128>(*console,
                    "%s: expected %" PRIi64 " got %" PRIi64
                    " (%" PRIi32 " mrev) %s\n",
                    p_name,
                    expected,
                    got,
                    milli,
                    ok ? "OK" : "FAIL");
  };

  check("start");
  step(1);
  expected += 1;
  check("one up (A leads)");
  step(-2);
  expected -= 2;
  check("two down (wraps below 0)");
  step(10);
  expected += 10;
  check("ten up");
  step(70'000);
  expected += 70'000;
  check("70,000 up (crosses 65,536)");
  step(-200'000);
  expected -= 200'000;
  check("200,000 down (three wraps)");

  // Jitter across a wrap point: go to just above -131,072 (counter 1), then
  // back and forth across it with interrupts running.
  auto const to_boundary = -131'072 + 1 - expected;
  step(to_boundary);
  expected += to_boundary;
  check("at counter 1");
  for (int i = 0; i < 5'000; i++) {
    step(-3);
    step(3);
  }
  check("5,000 jitters across the wrap");

  // Wraps while interrupts are masked: count() handles the pending flag
  {
    hal::cortex_m::interrupt_mask_guard const mask;
    step(-10);
    expected -= 10;
    auto const got = encoder.count();
    bool const ok = got == expected;
    failures += ok ? 0 : 1;
    step(20);
    expected += 20;
    auto const got2 = encoder.count();
    bool const ok2 = got2 == expected;
    failures += ok2 ? 0 : 1;
    hal::print<96>(*console,
                   "masked: %" PRIi64 " %s, %" PRIi64 " %s\n",
                   got,
                   ok ? "OK" : "FAIL",
                   got2,
                   ok2 ? "OK" : "FAIL");
  }
  check("after unmask");

  // Long run with wraps counted by the interrupt
  step(1'000'000);
  expected += 1'000'000;
  check("1,000,000 up");

  hal::print<48>(*console, "DONE failures=%d\n", failures);
  while (true) {
    hal::sleep_for(1s);
  }
}
