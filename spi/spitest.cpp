module;
#include <cinttypes>
module arm_mcu_demos;
import std;
import hal;
import hal.util;
import hal.arm_mcu;
using namespace std::chrono_literals;
namespace f1 = hal::stm32f1;
using hal::u32;
constexpr auto MHz = mp_units::si::mega<mp_units::si::hertz>;
auto reg(u32 a) -> u32 volatile& { return *reinterpret_cast<u32 volatile*>(a); }
// PA6 as an input pulled up or down, so an unconnected CIPO reads 1s or 0s
void pull(bool p_up)
{
  reg(0x40010800) = (reg(0x40010800) & ~(0xFU << 24)) | (0x8U << 24);
  reg(0x40010810) = p_up ? (1U << 6) : (1U << 22);
  hal::sleep_for(1ms);
}
template<class F> bool busy(F f)
{
  try { f(); } catch (hal::device_or_resource_busy const&) { return true; }
  return false;
}
void run(char const* p_name, hal::raw_spi_bus& p_bus, hal::output_pin& p_cs)
{
  static std::array<hal::byte, 1500> out, in;
  auto clock = resources::clock();
  p_bus.configure({ .clock_rate = 1 * MHz });
  // Seen by the logic analyzer
  std::array<hal::byte, 4> const sent{ 0xDE, 0xAD, 0xBE, 0xEF };
  std::array<hal::byte, 6> small{};
  p_cs.level(false); p_bus.transfer({ sent }, { small }); p_cs.level(true);
  std::uint32_t wrong = 0;
  for (bool const up : { true, false }) {
    pull(up);
    for (std::size_t const size : { 1, 2, 3, 255, 1500 }) {
      in.fill(0x5A);
      p_bus.transfer({ out }, { std::span(in).first(size) });
      for (std::size_t i = 0; i < in.size(); i++)
        wrong += in[i] != (i < size ? (up ? 0xFF : 0x00) : 0x5A);
    }
  }
  p_bus.configure({ .clock_rate = 18 * MHz });
  auto const t0 = clock->uptime();
  p_bus.transfer({ out }, { in });
  auto const t1 = clock->uptime();
  std::printf("%s: wrong bytes=%" PRIu32 ", 1500 bytes at 18 MHz in %" PRIu32 " us\n",
              p_name, wrong, u32((t1 - t0) / 72));
}
void application()
{
  static hal::stm32f1::output_pin cs({ .port = 'A', .pin = 4 });
  cs.level(true);
  hal::sleep_for(1500ms);
  while (true) {
    { f1::dma_spi bus(f1::peripheral::spi1);
      bool const twice = busy([] { f1::polled_spi other(f1::peripheral::spi1); });
      std::printf("peripheral taken -> busy=%d\n", twice);
      run("dma_spi", bus, cs); }
    hal::sleep_for(5ms);
    { auto c0 = f1::dma_channel::try_claim_any(); auto c1 = f1::dma_channel::try_claim_any(); auto c2 = f1::dma_channel::try_claim_any(); auto c3 = f1::dma_channel::try_claim_any(); auto c4 = f1::dma_channel::try_claim_any(); auto c5 = f1::dma_channel::try_claim_any(); auto c6 = f1::dma_channel::try_claim_any();
      std::printf("channels taken -> dma_spi busy=%d, peripheral free=%d\n",
        busy([] { f1::dma_spi bus(f1::peripheral::spi1); }), not f1::is_claimed(f1::peripheral::spi1));
      f1::polled_spi bus(f1::peripheral::spi1);
      run("polled_spi", bus, cs); }
    std::printf("done\n");
    hal::sleep_for(1500ms);
  }
}
