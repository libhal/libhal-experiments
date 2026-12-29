import std;
import hal;
import hal.util;
import hal.mac;
import hal.expander;

using namespace std::chrono_literals;
using namespace std::string_view_literals;
using namespace mp_units::si::unit_symbols;

namespace {
std::string exchange(hal::serial& p_port, std::string_view p_text, hal::time_duration p_wait)
{
  auto const before = p_port.receive_count();
  hal::write(p_port, p_text);
  hal::sleep_for(p_wait);
  std::string reply;
  auto const buffer = p_port.receive_buffer();
  for (auto i = before; i < p_port.receive_count(); i++) {
    auto const c = static_cast<char>(buffer[i]);
    if (c == '\r') { reply += "\\r"; } else if (c == '\a') { reply += "\\a"; } else { reply += c; }
  }
  return reply;
}
void start_firmware(hal::mac::serial& p_port)
{
  p_port.rts(false);
  p_port.dtr(true);
  hal::sleep_for(100ms);
  p_port.dtr(false);
  hal::sleep_for(100ms);
}
void expect_throw(std::string_view p_name, auto p_function)
{
  try { p_function(); std::println("{}: no exception", p_name); }
  catch (hal::exception const& e) { std::println("{}: {}", p_name, e.what()); }
}
}

int main(int argc, char const** argv)
{
  hal::mac::install_waiter_provider();
  std::println("ports: {}", argc - 1);
  static std::array<hal::byte, 1 << 20> buffer{};
  std::string const path = argv[1];
  {
    hal::mac::serial port(path, buffer, { .baud_rate = 2 * MHz });
    std::println("after open: dtr={} rts={} dsr={} cts={}", port.dtr(), port.rts(), port.dsr(), port.cts());
    start_firmware(port);
    std::println("after start: dtr={} rts={}", port.dtr(), port.rts());
    std::println("V at 2 Mbaud: '{}'", exchange(port, "V\r", 50ms));
    std::string many;
    for (int i = 0; i < 200; i++) { many += "V\r"; }
    auto const replies = exchange(port, many, 300ms);
    std::println("200 x V: {} characters of replies", replies.size());
    expect_throw("second open", [&]() { static std::array<hal::byte, 16> b{}; hal::mac::serial second(path, b); });
    expect_throw("3 Hz", [&]() { port.configure({ .baud_rate = 3 * Hz }); });
    expect_throw("50 MHz", [&]() { port.configure({ .baud_rate = 50 * MHz }); });
    port.configure({ .baud_rate = 2 * MHz });
    std::println("V after failed settings: '{}'", exchange(port, "V\r", 50ms));
    port.configure({ .baud_rate = 115'200 * Hz });
    std::println("V at 115,200 (should be garbage or nothing): {} characters", exchange(port, "V\r", 50ms).size());
    port.configure({ .baud_rate = 2 * MHz });
    static_cast<void>(exchange(port, "\r\r", 50ms));
    std::println("V back at 2 Mbaud: '{}'", exchange(port, "V\r", 50ms));
  }
  if (argc == 2) { return 0; }

  // Two CanOpeners on one bus
  static std::array<hal::byte, 1 << 20> buffer2{};
  hal::mac::serial a(path, buffer, { .baud_rate = 2 * MHz });
  hal::mac::serial b(argv[2], buffer2, { .baud_rate = 2 * MHz });
  start_firmware(a);
  start_firmware(b);
  static std::array<hal::can_message, 4096> ma{};
  static std::array<hal::can_message, 4096> mb{};
  hal::expander::canusb ca(a, ma, 1 * MHz);
  hal::expander::canusb cb(b, mb, 1 * MHz);
  hal::sleep_for(50ms);
  auto const run = [](std::string_view name, auto& from, auto& to) {
    auto const before = to.receive_count();
    constexpr hal::u32 count = 1000;
    for (hal::u32 i = 0; i < count; i++) {
      from.send({ .id = i & 0x7FF, .length = 8, .payload = { hal::byte(i), hal::byte(i >> 8), 2, 3, 4, 5, 6, 7 } });
      hal::sleep_for(300us);
    }
    hal::sleep_for(200ms);
    auto const received = to.receive_count() - before;
    auto const data = to.receive_buffer();
    hal::u32 wrong = 0;
    for (hal::usize i = 0; i < received; i++) {
      auto const& m = data[before + i];
      if (m.payload[0] != hal::byte(i) or m.payload[1] != hal::byte(i >> 8) or m.length != 8) { wrong++; }
    }
    std::println("{}: sent {}, received {}, wrong {}", name, count, received, wrong);
  };
  run("A to B", ca, cb);
  run("B to A", cb, ca);
}
