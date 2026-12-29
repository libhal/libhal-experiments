import std;
import hal;
import hal.util;
import hal.mac;

using namespace std::chrono_literals;
using namespace std::string_view_literals;
using namespace mp_units::si::unit_symbols;
using parity = hal::serial::settings::parity;

namespace {
std::string exchange(hal::serial& p_port, std::span<hal::byte const> p_data, hal::time_duration p_wait, bool p_hex)
{
  auto const before = p_port.receive_count();
  hal::write(p_port, p_data);
  hal::sleep_for(p_wait);
  std::string reply;
  auto const buffer = p_port.receive_buffer();
  for (auto i = before; i < p_port.receive_count(); i++) {
    if (p_hex) { reply += std::format("{:02X} ", buffer[i]); }
    else if (buffer[i] == '\r') { reply += "\\r"; }
    else { reply += static_cast<char>(buffer[i]); }
  }
  return reply;
}
void reset(hal::mac::serial& p_port, bool p_bootloader)
{
  p_port.rts(p_bootloader);
  p_port.dtr(true);
  hal::sleep_for(100ms);
  p_port.dtr(false);
  hal::sleep_for(100ms);
}
constexpr std::array<hal::byte, 2> version{ 'V', '\r' };
}

int main(int, char const** argv)
{
  hal::mac::install_waiter_provider();
  static std::array<hal::byte, 1 << 20> buffer{};
  std::string const name = argv[1];

  for (auto const* prefix : { "/dev/cu.", "/dev/tty." }) {
    auto const start = std::chrono::steady_clock::now();
    hal::mac::serial port(prefix + name, buffer, { .baud_rate = 2 * MHz });
    auto const took = std::chrono::steady_clock::now() - start;
    reset(port, false);
    std::println("{}{}: opened in {}, V: '{}'", prefix, name, std::chrono::duration_cast<std::chrono::milliseconds>(took), exchange(port, version, 20ms, false));
  }

  hal::mac::serial port("/dev/cu." + name, buffer, { .baud_rate = 2 * MHz });
  reset(port, false);
  int good = 0;
  for (int i = 0; i < 50; i++) {
    for (auto const rate : { 9'600u, 1'234'567u, 115'200u, 3u, 50'000'000u, 230'400u, 921'600u }) { port.configure({ .baud_rate = rate * Hz }); }
    port.configure({ .baud_rate = 2 * MHz });
    good += (exchange(port, version, 10ms, false) == "V0010\\r");
  }
  std::println("V after changing through 7 other rates, 50 times: {} right", good);

  // Data written just before a settings change must go out at the old rate
  good = 0;
  for (int i = 0; i < 50; i++) {
    // 2,000 carriage returns, then O (open the channel) would be a side effect,
    // so use the time instead: 960 bytes at 9,600 baud take 1 second
    if (i == 0) {
      port.configure({ .baud_rate = 9'600 * Hz });
      static std::array<hal::byte, 960> const zeros{};
      auto const start = std::chrono::steady_clock::now();
      hal::write(port, zeros);
      auto const written = std::chrono::steady_clock::now();
      port.configure({ .baud_rate = 2 * MHz });
      auto const changed = std::chrono::steady_clock::now();
      std::println("960 bytes at 9,600: write {}, then configure {}", std::chrono::duration_cast<std::chrono::milliseconds>(written - start), std::chrono::duration_cast<std::chrono::milliseconds>(changed - written));
    }
  }

  // The STM32's bootloader needs even parity, and answers at the rate of the
  // first byte. 0x79 means yes. Get (0x00 0xFF) only lists its commands.
  for (auto const rate : { 1'200u, 9'600u, 57'600u, 115'200u, 128'000u, 230'400u }) {
    port.configure({ .baud_rate = rate * Hz, .parity = parity::even });
    reset(port, true);
    constexpr std::array<hal::byte, 1> sync{ 0x7F };
    constexpr std::array<hal::byte, 2> get{ 0x00, 0xFF };
    auto const wait = rate < 9'600 ? 400ms : 60ms;
    auto const synced = exchange(port, sync, wait, true);
    std::println("bootloader at {}: {}| {}", rate, synced, exchange(port, get, wait, true));
  }
  port.configure({ .baud_rate = 115'200 * Hz, .parity = parity::odd });
  reset(port, true);
  constexpr std::array<hal::byte, 1> sync{ 0x7F };
  std::println("bootloader with odd parity (should not answer 79): '{}'", exchange(port, sync, 60ms, true));

  // More data than macOS buffers, with the chip in reset
  port.dtr(true);
  static std::array<hal::byte, 60'000> const big{};
  for (auto const rate : { 2'000'000u, 115'200u }) {
    port.configure({ .baud_rate = rate * Hz });
    auto const start = std::chrono::steady_clock::now();
    std::string result = "ok";
    try { hal::write(port, big); } catch (hal::exception const& e) { result = e.what(); }
    std::println("60,000 bytes at {}: {} after {}", rate, result, std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start));
  }
  port.configure({ .baud_rate = 2 * MHz });
  reset(port, false);
  std::println("V at the end: '{}'", exchange(port, version, 20ms, false));
}
