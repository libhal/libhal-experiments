import std;
import hal;
import hal.util;
import hal.mac;

using namespace std::chrono_literals;
using namespace mp_units::si::unit_symbols;
using clk = std::chrono::steady_clock;

// Usage: limit <port>. Sends zeros and reads and drives DTR, RTS, DSR and CTS.
int main(int, char const** argv)
{
  hal::mac::install_waiter_provider();
  static std::array<hal::byte, 65'536> buffer{};
  using hal::mac::serial;
  serial port(argv[1], buffer, { .baud_rate = 2 * MHz });

  serial::output_pin dtr(port, serial::output_signal::dtr);
  serial::output_pin rts(port, serial::output_signal::rts);
  serial::input_pin dsr(port, serial::input_signal::dsr);
  serial::input_pin cts(port, serial::input_signal::cts);
  std::println("after opening: dtr {} rts {} (want false false), dsr {} cts {}", dtr.level(), rts.level(), dsr.level(), cts.level());
  int wrong = 0;
  for (int i = 0; i < 8; i++) {
    bool const d = (i & 1) != 0;
    bool const r = (i & 2) != 0;
    dtr.level(d);
    rts.level(r);
    wrong += (dtr.level() != d) + (rts.level() != r) + (port.dtr() == d) + (port.rts() == r);
  }
  std::println("pins after 8 changes: {} wrong", wrong);
  // Both signals off, so that the chip runs normally
  rts.level(true);
  dtr.level(true);

  static std::array<hal::byte, 60'000> const zeros{};
  for (auto const [rate, count] : { std::pair{ 2'000'000u, 60'000u }, { 921'600u, 60'000u }, { 115'200u, 60'000u }, { 9'600u, 40'000u } }) {
    port.configure({ .baud_rate = rate * Hz });
    auto const start = clk::now();
    std::string result = "ok";
    try {
      port.write({ std::span<hal::byte const>(zeros).first(count) });
    } catch (hal::exception const& error) {
      result = error.what();
    }
    auto const took = std::chrono::duration<double>(clk::now() - start).count();
    std::println("{} bytes at {}: {} after {:.2f} s (sending takes {:.2f} s)", count, rate, result, took, count * 10.0 / rate);
  }
  port.configure({ .baud_rate = 115'200 * Hz });
}
