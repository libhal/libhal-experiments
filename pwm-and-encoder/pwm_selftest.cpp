// Scratch, not committed: checks that frequency changes keep the duty cycle.
module;

#include <chrono>
#include <cinttypes>
#include <cstdint>

module arm_mcu_demos;

import hal;
import hal.util;

namespace {
// GPIOB IDR
// NOLINTNEXTLINE
auto* const gpiob_idr = reinterpret_cast<std::uint32_t volatile*>(0x4001'0C08);

void measure(hal::serial& p_console,
             hal::steady_clock& p_clock,
             char const* p_label,
             std::uint32_t p_ms)
{
  auto const hz = p_clock.frequency().numerical_value_in(mp_units::si::hertz);
  auto const end = p_clock.uptime() + (std::uint64_t{ hz } * p_ms / 1000U);
  std::uint32_t samples = 0;
  std::uint32_t highs = 0;
  std::uint32_t rises = 0;
  bool last = false;
  while (p_clock.uptime() < end) {
    for (int i = 0; i < 64; i++) {
      bool const high = ((*gpiob_idr >> 1U) & 1U) != 0U;
      samples++;
      highs += high ? 1U : 0U;
      rises += (high and not last) ? 1U : 0U;
      last = high;
    }
  }
  auto const permille = static_cast<std::uint32_t>(
    (std::uint64_t{ highs } * 1000U) / samples);
  hal::print<96>(p_console,
                 "%s: %" PRIu32 ".%" PRIu32 "%% high, %" PRIu32 " Hz\n",
                 p_label,
                 permille / 10U,
                 permille % 10U,
                 rises * 1000U / p_ms);
}
}  // namespace

void application()
{
  using namespace std::chrono_literals;
  auto console = resources::console();
  auto clock = resources::clock();
  auto group = resources::pwm_group();
  auto channel = resources::pwm_channel();
  hal::write(*console, "PWM selftest\n");

  group->frequency(20'000 * mp_units::si::hertz);
  channel->duty_cycle(16'384);  // 25%
  hal::sleep_for(10ms);
  measure(*console, *clock, "20 kHz, set 25%", 200);
  group->frequency(1'000 * mp_units::si::hertz);
  hal::sleep_for(10ms);
  measure(*console, *clock, "-> 1 kHz, kept", 200);
  group->frequency(50 * mp_units::si::hertz);
  hal::sleep_for(50ms);
  measure(*console, *clock, "-> 50 Hz, kept", 1000);
  channel->duty_cycle(49'151);  // 75%
  hal::sleep_for(50ms);
  measure(*console, *clock, "50 Hz, set 75%", 1000);
  group->frequency(20'000 * mp_units::si::hertz);
  hal::sleep_for(10ms);
  measure(*console, *clock, "-> 20 kHz, kept", 200);
  channel->duty_cycle(65'535);
  group->frequency(1'000 * mp_units::si::hertz);
  hal::sleep_for(10ms);
  measure(*console, *clock, "100% -> 1 kHz", 200);
  hal::write(*console, "DONE\n");
  while (true) {
    hal::sleep_for(1s);
  }
}
