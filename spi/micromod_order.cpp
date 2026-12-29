#define FIRST_UART 0
import std;
import hal;
import hal.util;
import hal.micromod;
using namespace std::chrono_literals;
constexpr auto MHz = mp_units::si::mega<mp_units::si::hertz>;
template<class F> char const* outcome(F f)
{
  try { f(); return "works"; } catch (hal::device_or_resource_busy const&) { return "busy"; }
}
void send(hal::raw_spi_bus& p_bus, hal::byte p_id)
{
  static hal::no_op_lock single_context;
  hal::spi_bus_manager bus(p_bus, single_context);
  hal::spi_bus_channel device(bus, hal::micromod::spi_chip_select(), { .clock_rate = 1 * MHz });
  std::array<hal::byte, 3> const sent{ p_id, 0xCA, 0xFE };
  device.transfer({ sent }, {});
}
void application()
{
  static std::array<hal::byte, 8> buffer, console; hal::micromod::connect_stdio(console);
  hal::sleep_for(1500ms);
#if FIRST_UART
  std::printf("uart2: %s\n", outcome([] { std::ignore = hal::micromod::uart2(buffer); }));
  std::printf("spi after uart2: %s\n", outcome([] { send(*hal::micromod::spi(), 1); }));
  std::printf("polled_spi after uart2: %s\n", outcome([] { send(*hal::micromod::polled_spi(), 2); }));
#else
  std::printf("spi: %s\n", outcome([] { send(*hal::micromod::spi(), 3); }));
  std::printf("uart2 after spi: %s\n", outcome([] { std::ignore = hal::micromod::uart2(buffer); }));
  std::printf("polled_spi after spi: %s\n", outcome([] { send(*hal::micromod::polled_spi(), 4); }));
#endif
  std::printf("done\n");
  while (true) hal::sleep_for(1s);
}
