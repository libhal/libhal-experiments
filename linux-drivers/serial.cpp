#include <boost/ut.hpp>

import std;

import hal;
import hal.gnu_linux;

using hal::gnu_linux::serial;
using namespace std::chrono_literals;

template<typename T>
char const* outcome(T&& p_call)
{
  try {
    p_call();
    return "works";
  } catch (hal::operation_not_supported const&) {
    return "operation_not_supported";
  } catch (hal::not_connected const&) {
    return "not_connected";
  } catch (hal::device_or_resource_busy const&) {
    return "device_or_resource_busy";
  } catch (hal::timed_out const&) {
    return "timed_out";
  } catch (hal::io_error const&) {
    return "io_error";
  }
}

// hw_serial <adapter whose other end echoes>
int main(int p_count, char const** p_arguments)
{
  using namespace boost::ut;
  if (p_count != 2) {
    return 0;
  }
  using settings = hal::serial::settings;
  using mp_units::si::hertz;
  hal::gnu_linux::install_waiter_provider();
  static std::vector<hal::byte> buffer(65'536);
  serial port(p_arguments[1], buffer, { .baud_rate = 2'000'000 * hertz });

  std::println("second open: {}", outcome([&]() {
                 std::array<hal::byte, 8> other{};
                 serial(p_arguments[1], other);
               }));

  auto const echo = [&port](std::size_t p_size) {
    std::vector<hal::byte> data(p_size);
    for (hal::u32 i = 0; i < p_size; i++) {
      data[i] = static_cast<hal::byte>((i * 7U) ^ (i >> 8U));
    }
    auto const before = port.receive_count();
    port.write({ data });
    for (int i = 0; i < 3000 and port.receive_count() - before < p_size; i++) {
      hal::sleep_for(1ms);
    }
    auto const received = port.receive_buffer();
    bool same = port.receive_count() - before == p_size;
    for (std::size_t i = 0; i < p_size and same; i++) {
      same = received[before + i] == data[i];
    }
    return same;
  };
  expect(echo(256)) << "256 bytes";
  for (int i = 0; i < 10; i++) {
    expect(echo(4'000)) << "4,000 bytes";
  }

  for (auto const rate : { 300, 9'600, 12'345, 115'200, 230'400, 921'600, 3'000'000, 50'000'000 }) {
    std::println("{} baud: {}", rate, outcome([&]() {
                   port.configure({ .baud_rate = rate * hertz });
                 }));
  }
  for (auto const parity : { settings::parity::even, settings::parity::odd, settings::parity::forced1, settings::parity::forced0 }) {
    std::println("parity {}: {}", static_cast<int>(parity), outcome([&]() {
                   port.configure({ .parity = parity });
                 }));
  }
  std::println("two stop bits: {}", outcome([&]() {
                 port.configure({ .stop = settings::stop_bits::two });
               }));
  port.configure({});
  expect(echo(256)) << "after the changes";
  for (bool const on : { true, false }) {
    std::println("dtr({}): {}, rts({}): {}", on, outcome([&]() { port.dtr(on); }), on, outcome([&]() { port.rts(on); }));
    std::println("  reads dtr {} rts {} dsr {} cts {}", port.dtr(), port.rts(), port.dsr(), port.cts());
  }
  std::println("UNPLUG NOW");
  std::fflush(nullptr);
  std::array<hal::byte, 1> const data{ 'A' };
  for (int i = 0; i < 100; i++) {
    hal::sleep_for(100ms);
    std::string const result = outcome([&]() { port.write({ data }); });
    if (result != "works") {
      std::println("unplugged write: {}", result);
      std::println("unplugged dtr: {}", outcome([&]() { port.dtr(true); }));
      break;
    }
  }
  std::println("SERIAL CHECKS DONE");
}
