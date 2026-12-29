// Scratch, not for commit: prints from the main context and an interrupt.
module;
#include <cinttypes>
#include <cstdio>
module arm_mcu_demos;
import std;
import hal;
import hal.arm_mcu.cortex_m;
namespace {
class recording_serial final : public hal::serial
{
public:
  hal::usize volatile largest = 0;
  std::uint32_t volatile over = 0;
private:
  void driver_configure(settings const&) override {}
  void driver_write(mem::scatter_span<hal::byte const> p_data) override
  {
    hal::usize total = 0;
    for (auto const& part : p_data) { total += part.size(); }
    if (total > largest) { largest = total; }
    if (total > 64) { over = over + 1; }
  }
  hal::circular_span<hal::byte const> driver_receive_buffer() override { return std::span<hal::byte const>(m_byte); }
  hal::usize driver_receive_count() override { return 0; }
  std::array<hal::byte, 1> m_byte{};
};
struct isr_printer final : hal::timed_callback
{
  std::uint32_t volatile count = 0;
  void callback() noexcept override { std::putchar('x'); count = count + 1; }
};
recording_serial recorder;
}  // namespace
void application()
{
  using namespace std::chrono_literals;
  std::puts("race trial start");
  hal::cortex_m::connect_stdio(recorder);
  auto timer = resources::timer();
  static isr_printer printer;
  {
    auto const subscription = timer->on_expire(printer);
    timer->schedule(20us, hal::timer_mode::periodic);
    for (std::uint32_t i = 0; i < 2'000'000; i++) {
      std::putchar((i % 70) == 69 ? '\n' : 'y');
    }
    timer->cancel();
  }
  hal::cortex_m::connect_stdio(resources::console());
  while (true) {
    std::printf("\nisr prints=%" PRIu32 " largest write=%" PRIuPTR " writes over 64=%" PRIu32 "\n",
      std::uint32_t(printer.count), hal::usize(recorder.largest), std::uint32_t(recorder.over));
    hal::sleep_for(1s);
  }
}
