#include <fcntl.h>
#include <stdlib.h>
#include <unistd.h>
import std;
import hal;
import hal.util;
import hal.mac;
import hal.expander;
import hal.actuator;
using namespace std::chrono_literals;

struct filter final : hal::can_mask_filter { void driver_allow(std::optional<hal::can_mask>) override {} };

int main()
{
  hal::mac::install_waiter_provider();
  int const motor = ::posix_openpt(O_RDWR | O_NOCTTY);
  ::grantpt(motor); ::unlockpt(motor);
  // Answers each frame for ID 0x141 with its first byte, then a counter
  std::atomic<int> commands = 0;
  std::thread simulated([&]() {
    std::string line; char c = 0; unsigned n = 0;
    while (::read(motor, &c, 1) == 1) {
      if (c != '\r') { line += c; continue; }
      if (line.starts_with("t141") and line.size() >= 7) {
        n = (n + 1) & 0xFF;
        auto reply = line.substr(0, 7);
        for (int i = 0; i < 7; i++) { reply += std::format("{:02X}", n); }
        reply += "\rt2221AA\r";  // and a frame for someone else
        std::ignore = ::write(motor, reply.data(), reply.size());
        commands++;
      }
      line.clear();
    }
  });
  static std::array<hal::byte, 4096> bytes{};
  static std::array<hal::can_message, 64> messages{};
  hal::mac::serial port(::ptsname(motor), bytes, { .baud_rate = 2'000'000 * mp_units::si::hertz });
  hal::mac::serial::interrupt port_interrupt(port);
  hal::expander::canusb canusb(port, messages, 1'000'000 * mp_units::si::hertz);
  hal::expander::canusb::interrupt can_interrupt(canusb, port_interrupt);
  filter f; hal::mac::steady_clock clock; hal::no_op_lock lock;
  {
    hal::actuator::rmd_drc drc(canusb, can_interrupt, f, clock, lock, { .id = 1, .reply_timeout = 100ms });
    int late = 0; int wrong = 0; std::vector<double> times;
    for (int i = 0; i < 20'000; i++) {
      auto const before = drc.feedback().replies;
      auto const start = std::chrono::steady_clock::now();
      try { drc.request(hal::actuator::rmd_drc::read::status_2); } catch (hal::timed_out const&) { late++; continue; }
      times.push_back(std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count());
      auto const now = drc.feedback();
      // The first two commands were the constructor's
      if (now.replies != before + 1 or now.status_2_reply[0] != static_cast<hal::byte>(now.replies)) { wrong++; }
    }
    std::ranges::sort(times);
    std::println("20,000 requests: {} timed out, {} wrong, median {:.0f} us, 99% {:.0f} us, longest {:.0f} us", late, wrong, times[times.size() / 2], times[times.size() * 99 / 100], times.back());
    std::println("messages received by the canusb: {}, commands {}", canusb.receive_count(), commands.load());
  }
  std::_Exit(0);
}
