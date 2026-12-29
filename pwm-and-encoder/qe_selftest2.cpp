// Scratch self-test, not committed: drives PA6/PA7 as GPIO outputs in
// quadrature (looped back into TIM3 CH1/CH2 through the pins' input path) and
// checks the compare-checkpoint encoder's count and interrupt count.
module;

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
// NOLINTNEXTLINE
auto* const dwt_cyccnt = reinterpret_cast<std::uint32_t volatile*>(0xE000'1004);

int phase = 2;  // 0..3 : (A,B) = 00, 10, 11, 01. Starts high, as the pull-ups hold it
int delay = 20;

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
  for (int volatile i = 0; i < delay; i = i + 1) {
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

std::uint32_t interrupts()
{
  return hal::stm32f1::scratch_interrupt_count;
}
}  // namespace

void application()
{
  auto console = resources::console();
  hal::write(*console, "QE compare selftest\n");

  hal::stm32f1::quadrature_encoder<hal::stm32f1::peripheral::timer3,
                                   hal::stm32f1::pa6,
                                   hal::stm32f1::pa7>
    encoder(1.0f);
  // Take over PA6/PA7 as push-pull outputs, 50 MHz: MODE = 0b11, CNF = 0b00
  gpioa->bsrr = (1U << 6U) | (1U << 7U);
  gpioa->crl = (gpioa->crl & 0x00FF'FFFFU) | 0x3300'0000U;
  for (int volatile i = 0; i < 100'000; i = i + 1) {
  }

  std::int64_t expected = 0;
  int failures = 0;
  auto check = [&](char const* p_name) {
    auto const got = encoder.count();
    bool const ok = got == expected;
    failures += ok ? 0 : 1;
    hal::print<160>(*console,
                    "%s: expected %" PRIi64 " got %" PRIi64
                    ", interrupts %" PRIu32 " %s\n",
                    p_name,
                    expected,
                    got,
                    interrupts(),
                    ok ? "OK" : "FAIL");
  };
  auto check_interrupts = [&](char const* p_name,
                              std::uint32_t p_before,
                              std::uint32_t p_max) {
    auto const taken = interrupts() - p_before;
    bool const ok = taken <= p_max;
    failures += ok ? 0 : 1;
    hal::print<128>(*console,
                    "%s: %" PRIu32 " interrupts (at most %" PRIu32 ") %s\n",
                    p_name,
                    taken,
                    p_max,
                    ok ? "OK" : "FAIL");
  };

  check("start");
  step(1);
  expected += 1;
  check("one up (A leads)");
  step(-2);
  expected -= 2;
  check("two down, below 0");

  // Jitter at the old wrap point (counter 0), where the encoder starts
  {
    auto const before = interrupts();
    for (int i = 0; i < 5'000; i++) {
      step(-3);
      step(3);
    }
    check("5,000 jitters across counter 0");
    check_interrupts("  jitter at 0", before, 0);
  }

  // Up to the first compare (checkpoint 0, compare at 16,384), then jitter
  // across it
  {
    auto const to_compare = 16'384 - expected;
    step(to_compare);
    expected += to_compare;
    check("at the compare point, 16,384");
    auto const before = interrupts();
    for (int i = 0; i < 5'000; i++) {
      step(-3);
      step(3);
    }
    check("5,000 jitters across that point");
    check_interrupts("  jitter at a compare", before, 1);
  }

  // Masked: cross the next compare (checkpoint 16,384, compare 32,768) and
  // come back before the interrupt can run
  {
    auto const before = interrupts();
    {
      hal::cortex_m::interrupt_mask_guard const mask;
      step(16'384);
      step(-400);
      expected += 16'384 - 400;
      auto const got = encoder.count();
      bool const ok = got == expected;
      failures += ok ? 0 : 1;
      hal::print<96>(*console,
                     "masked cross and back: %" PRIi64 " %s\n",
                     got,
                     ok ? "OK" : "FAIL");
    }
    check("  after unmask");
    check_interrupts("  cross and back", before, 1);
  }

  // Masked: 32,767 counts from the checkpoint, the documented limit
  {
    std::int64_t const checkpoint = expected;  // update() ran at unmask
    hal::cortex_m::interrupt_mask_guard const mask;
    step(32'767);
    expected += 32'767;
    auto const got = encoder.count();
    bool const ok = got == expected;
    failures += ok ? 0 : 1;
    hal::print<96>(*console,
                   "masked 32,767 from checkpoint %" PRIi64 ": %" PRIi64
                   " %s\n",
                   checkpoint,
                   got,
                   ok ? "OK" : "FAIL");
  }
  check("  after unmask");

  step(70'000);
  expected += 70'000;
  check("70,000 up");
  step(-200'000);
  expected -= 200'000;
  check("200,000 down");

  {
    auto const before = interrupts();
    step(1'000'000);
    expected += 1'000'000;
    check("1,000,000 up");
    check_interrupts("  1,000,000 up", before, 62);
  }

  // As fast as the CPU can step, no delay
  {
    delay = 0;
    auto const before = interrupts();
    auto const start = *dwt_cyccnt;
    step(-1'000'000);
    auto const cycles = *dwt_cyccnt - start;
    expected -= 1'000'000;
    check("1,000,000 down, no delay");
    check_interrupts("  fast", before, 62);
    hal::print<96>(*console,
                   "  %" PRIu32 " cycles, %" PRIu32 " per count\n",
                   cycles,
                   cycles / 1'000'000U);
  }

  hal::print<48>(*console, "DONE failures=%d\n", failures);
  while (true) {
    for (int volatile i = 0; i < 1'000'000; i = i + 1) {
    }
  }
}
