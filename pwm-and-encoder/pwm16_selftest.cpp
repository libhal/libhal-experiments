// Scratch, not committed: board test of the pwm16-based STM32F1 pwm.
module;

#include <array>
#include <chrono>
#include <cinttypes>
#include <cstdint>

module arm_mcu_demos;

import hal;
import hal.util;
import hal.arm_mcu.stm32f1;

namespace {
// GPIOB IDR
// NOLINTNEXTLINE
auto* const gpiob_idr = reinterpret_cast<std::uint32_t volatile*>(0x4001'0C08);
int failures = 0;

/// Per mille high and rising edges per second on GPIOB pin `p_bit`
void measure(hal::serial& p_console,
             hal::steady_clock& p_clock,
             char const* p_label,
             std::uint32_t p_bit,
             std::uint32_t p_ms,
             std::uint32_t p_expected_permille)
{
  auto const hz = p_clock.frequency().numerical_value_in(mp_units::si::hertz);
  auto const end = p_clock.uptime() + (std::uint64_t{ hz } * p_ms / 1000U);
  std::uint32_t samples = 0;
  std::uint32_t highs = 0;
  std::uint32_t rises = 0;
  bool last = ((*gpiob_idr >> p_bit) & 1U) != 0U;
  while (p_clock.uptime() < end) {
    for (int i = 0; i < 64; i++) {
      bool const high = ((*gpiob_idr >> p_bit) & 1U) != 0U;
      samples++;
      highs += high ? 1U : 0U;
      rises += (high and not last) ? 1U : 0U;
      last = high;
    }
  }
  auto const permille = static_cast<std::uint32_t>(
    (std::uint64_t{ highs } * 1000U) / samples);
  auto const diff = (permille > p_expected_permille)
                      ? (permille - p_expected_permille)
                      : (p_expected_permille - permille);
  bool const ok = diff <= 3;
  failures += ok ? 0 : 1;
  hal::print<128>(p_console,
                  "%s: PB%" PRIu32 " %" PRIu32 ".%" PRIu32 "%% high, %" PRIu32
                  " Hz %s\n",
                  p_label,
                  p_bit,
                  permille / 10U,
                  permille % 10U,
                  rises * 1000U / p_ms,
                  ok ? "OK" : "FAIL");
}

void report_frequency(hal::serial& p_console,
                      hal::pwm16& p_pwm,
                      std::uint32_t p_expected)
{
  auto const got = static_cast<std::uint32_t>(
    p_pwm.frequency().numerical_value_in(mp_units::si::hertz));
  bool const ok = got == p_expected;
  failures += ok ? 0 : 1;
  hal::print<96>(p_console,
                 "frequency(): asked %" PRIu32 ", read back %" PRIu32 " %s\n",
                 p_expected,
                 got,
                 ok ? "OK" : "FAIL");
}

void check(hal::serial& p_console, char const* p_label, bool p_ok)
{
  failures += p_ok ? 0 : 1;
  hal::print<96>(p_console, "%s %s\n", p_label, p_ok ? "OK" : "FAIL");
}
}  // namespace

void application()
{
  using namespace std::chrono_literals;
  using namespace hal::stm32f1;
  auto console = resources::console();
  auto clock = resources::clock();
  hal::write(*console, "PWM16 selftest\n");

  {
    pwm<timer3_pb0, timer3_pb1> motors;
    auto const pb0 = motors.channel<timer3_pb0>();
    auto const pb1 = motors.channel<timer3_pb1>();
    auto const all = motors.channels();
    check(*console, "two channels", all.size() == 2);

    report_frequency(*console, motors, 20'000);
    pb1.duty_cycle(16'384);  // 25%
    hal::sleep_for(10ms);
    measure(*console, *clock, "20 kHz, PB1 set 25%", 1, 200, 250);
    measure(*console, *clock, "20 kHz, PB0 untouched", 0, 200, 0);

    motors.frequency(1'000 * mp_units::si::hertz);
    report_frequency(*console, motors, 1'000);
    hal::sleep_for(10ms);
    measure(*console, *clock, "-> 1 kHz, PB1 kept", 1, 200, 250);

    motors.frequency(50 * mp_units::si::hertz);
    report_frequency(*console, motors, 50);
    hal::sleep_for(50ms);
    measure(*console, *clock, "-> 50 Hz, PB1 kept", 1, 1000, 250);

    // Batch write through the view: channel 0 = PB0, channel 1 = PB1
    motors.frequency(1'000 * mp_units::si::hertz);
    all.duty_cycles(std::array<hal::u16, 2>{ 49'151, 32'768 });  // 75%, 50%
    hal::sleep_for(10ms);
    measure(*console, *clock, "batch, PB0 75%", 0, 200, 750);
    measure(*console, *clock, "batch, PB1 50%", 1, 200, 500);

    // The single channels and the view drive the same outputs
    pb0.duty_cycle(0);
    all[1].duty_cycle(65'535);
    hal::sleep_for(10ms);
    measure(*console, *clock, "PB0 0%", 0, 200, 0);
    measure(*console, *clock, "PB1 100%", 1, 200, 1000);

    // The frequency change keeps both
    motors.frequency(20'000 * mp_units::si::hertz);
    report_frequency(*console, motors, 20'000);
    hal::sleep_for(10ms);
    measure(*console, *clock, "-> 20 kHz, PB0 kept 0%", 0, 200, 0);
    measure(*console, *clock, "-> 20 kHz, PB1 kept 100%", 1, 200, 1000);

    // A second pwm on TIM3 is busy
    bool busy = false;
    try {
      pwm<timer3_pa6> other;
    } catch (hal::device_or_resource_busy const&) {
      busy = true;
    }
    check(*console, "second TIM3 pwm is busy", busy);
  }

  // Destroyed: TIM3 and its pins are free again
  bool rebuilt = true;
  try {
    pwm<timer3_pb4, timer3_pb1> again;  // the partial remap this time
    auto const pb1 = again.channel<timer3_pb1>();
    pb1.duty_cycle(16'384);
    hal::sleep_for(10ms);
    measure(*console, *clock, "rebuilt, partial remap, PB1 25%", 1, 200, 250);
  } catch (...) {
    rebuilt = false;
  }
  check(*console, "rebuilt after destruction", rebuilt);

  hal::print<48>(*console, "DONE failures=%d\n", failures);
  while (true) {
    hal::sleep_for(1s);
  }
}
