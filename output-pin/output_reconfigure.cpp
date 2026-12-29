// Scratch hardware check for arm-mcu#291. Not committed.
module arm_mcu_demos;

import std;

import hal;

namespace {
std::uint32_t read_register(std::uintptr_t p_address)
{
  // NOLINTNEXTLINE(performance-no-int-to-ptr)
  return *reinterpret_cast<std::uint32_t volatile*>(p_address);
}
}  // namespace

void application()
{
  using namespace std::chrono_literals;
  auto console = resources::console();
  auto led = resources::status_led();  // PC13
  constexpr std::uintptr_t gpioc_crh = 0x4001'1004;
  constexpr std::uintptr_t gpioc_odr = 0x4001'100C;

  auto report = [&](char const* p_step) {
    auto const odr = static_cast<unsigned>((read_register(gpioc_odr) >> 13U) & 1U);
    auto const mode = static_cast<unsigned>((read_register(gpioc_crh) >> 20U) & 0xFU);
    hal::print<96>(*console, "%-26s ODR13=%u CNF/MODE=0x%X\n", p_step, odr, mode);
  };

  hal::sleep_for(500ms);
  hal::write(*console, "\n== output_reconfigure ==\n");
  report("after construction");
  led->level(true);
  report("level(true)");
  led->configure({ .open_drain = true });
  report("configure(open_drain)");
  led->configure({});
  report("configure(push_pull)");
  led->level(false);
  report("level(false)");
  led->configure({ .open_drain = true });
  report("configure(open_drain)");
  led->configure({});
  report("configure(push_pull)");
  hal::write(*console, "== done ==\n");

  while (true) {
    hal::sleep_for(1s);
  }
}
