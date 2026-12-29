import std;
import hal;
import hal.util;
import hal.mac;

using namespace std::chrono_literals;
using namespace mp_units::si::unit_symbols;
using clk = std::chrono::steady_clock;

int main(int, char const** argv)
{
  hal::mac::install_waiter_provider();
  static std::array<hal::byte, 1 << 20> buffer{};
  std::string const name = argv[1];
  constexpr std::array<hal::byte, 2> version{ 'V', '\r' };
  auto const reset = [](hal::mac::serial& p_port, bool p_bootloader, hal::time_duration p_start) {
    p_port.rts(p_bootloader);
    p_port.dtr(true);
    hal::sleep_for(100ms);
    p_port.dtr(false);
    hal::sleep_for(p_start);
  };
  // Milliseconds until 6 bytes arrive, or -1 after p_limit. Prints what came if not 6.
  auto const ask = [&](hal::mac::serial& p_port, std::chrono::milliseconds p_limit) {
    auto const before = p_port.receive_count();
    auto const start = clk::now();
    p_port.write({ std::span<hal::byte const>(version) });
    while (p_port.receive_count() - before < 6) {
      if (clk::now() - start > p_limit) {
        std::print("[{} bytes:", p_port.receive_count() - before);
        for (auto i = before; i < p_port.receive_count(); i++) { std::print(" {:02X}", p_port.receive_buffer()[i]); }
        std::print("] ");
        return -1.0;
      }
      std::this_thread::sleep_for(100us);
    }
    return std::chrono::duration<double, std::milli>(clk::now() - start).count();
  };
  hal::mac::serial port("/dev/cu." + name, buffer, { .baud_rate = 2 * MHz });
  for (auto const start_time : { 5ms, 20ms, 50ms, 100ms, 300ms }) {
    std::print("first V, {} after reset:", start_time);
    for (int i = 0; i < 6; i++) { reset(port, false, start_time); std::print(" {:.1f}", ask(port, 300ms)); }
    std::println("");
  }
  auto const steady = [&](std::string_view p_name, bool p_change) {
    std::vector<double> times; int missed = 0;
    for (int i = 0; i < 300; i++) {
      if (p_change) { port.configure({ .baud_rate = 115'200 * Hz }); port.configure({ .baud_rate = 2 * MHz }); }
      auto const t = ask(port, 200ms);
      if (t < 0) { missed++; } else { times.push_back(t); }
    }
    std::ranges::sort(times);
    std::println("{}: missed {}, median {:.1f} ms, 99% {:.1f} ms, longest {:.1f} ms", p_name, missed, times[times.size() / 2], times[times.size() * 99 / 100], times.back());
  };
  steady("300 x V", false);
  steady("300 x V after a rate change", true);

  // Parity: sync, then Get
  for (int kind = 0; kind < 3; kind++) {
    using settings = hal::serial::settings;
    auto s = settings{ .baud_rate = 115'200 * Hz };
    if (kind == 0) { s.parity = settings::parity::even; }
    if (kind == 1) { s.parity = settings::parity::odd; }
    port.configure(s);
    reset(port, true, 100ms);
    auto const before = port.receive_count();
    constexpr std::array<hal::byte, 1> sync{ 0x7F };
    constexpr std::array<hal::byte, 2> get{ 0x00, 0xFF };
    port.write({ std::span<hal::byte const>(sync) }); hal::sleep_for(60ms);
    port.write({ std::span<hal::byte const>(get) }); hal::sleep_for(60ms);
    std::print("bootloader, {}:", kind == 0 ? "even" : kind == 1 ? "odd" : "none");
    for (auto i = before; i < port.receive_count(); i++) { std::print(" {:02X}", port.receive_buffer()[i]); }
    std::println("");
  }
  port.configure({ .baud_rate = 2 * MHz });
  reset(port, false, 100ms);
}
