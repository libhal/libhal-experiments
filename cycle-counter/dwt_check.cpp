module arm_mcu_demos;

import std;

import hal;
import hal.arm_mcu.cortex_m;

namespace {
struct dwt_log
{
  std::uint32_t demcr;           // last DEMCR seen
  std::uint32_t loops;           // main loop passes
  std::uint32_t trcena_cleared;  // passes that saw TRCENA = 0
  std::uint32_t cyccnt;          // last CYCCNT seen
};
}  // namespace

dwt_log volatile g_dwt{};

void application()
{
  // Enables TRCENA and CYCCNTENA, like the demos' clock did
  static hal::cortex_m::dwt_counter counter(72'000'000.0f * hal::hertz::unit);
  auto* const demcr = reinterpret_cast<std::uint32_t volatile*>(0xE000'EDFC);
  auto* const cyccnt = reinterpret_cast<std::uint32_t volatile*>(0xE000'1004);
  while (true) {
    auto const value = *demcr;
    g_dwt.demcr = value;
    g_dwt.cyccnt = *cyccnt;
    g_dwt.loops = g_dwt.loops + 1;
    if ((value & (1U << 24U)) == 0) {
      g_dwt.trcena_cleared = g_dwt.trcena_cleared + 1;
    }
  }
}
