#include <boost/ut.hpp>

import std;

import hal;
import hal.util;
import hal.gnu_linux;

// hw_i2c <bus with a 24C02 EEPROM at 0x50 and a TMP105 at 0x48>
int main(int p_count, char const** p_arguments)
{
  using namespace boost::ut;
  using namespace std::chrono_literals;
  if (p_count != 2) {
    return 0;
  }
  hal::gnu_linux::install_waiter_provider();
  static std::string const path = p_arguments[1];

  "probe finds the devices"_test = []() {
    hal::gnu_linux::i2c bus(path);
    std::vector<int> found;
    for (hal::byte address = 0x08; address < 0x78; address++) {
      std::array<hal::byte, 1> data{};
      try {
        bus.transaction(address, {}, { data });
        found.push_back(address);
      } catch (hal::no_such_device const&) {
        continue;
      }
    }
    std::println("found {}", found);
    expect(found == std::vector<int>{ 0x48, 0x50 });
  };
  "a missing device throws for writes and write-then-reads"_test = []() {
    hal::gnu_linux::i2c bus(path);
    std::array<hal::byte, 1> const out{ 0 };
    std::array<hal::byte, 1> in{};
    expect(throws<hal::no_such_device>(
      [&]() { bus.transaction(0x20, { out }, {}); }));
    expect(throws<hal::no_such_device>(
      [&]() { bus.transaction(0x20, { out }, { in }); }));
  };
  "EEPROM returns what was written, in several pieces"_test = []() {
    hal::gnu_linux::i2c bus(path, { .slack = 2s });
    std::array<hal::byte, 1> const start{ 0x10 };
    std::array<hal::byte, 3> const first{ 0xDE, 0xAD, 0x01 };
    std::array<hal::byte, 2> const second{ 0xBE, 0xEF };
    bus.transaction(0x50, { start, first, second }, {});
    hal::sleep_for(10ms);
    std::array<hal::byte, 2> a{};
    std::array<hal::byte, 3> b{};
    bus.transaction(0x50, { start }, { a, b });
    std::println("{::x} {::x}", a, b);
    expect(a == std::array<hal::byte, 2>{ 0xDE, 0xAD });
    expect(b == std::array<hal::byte, 3>{ 0x01, 0xBE, 0xEF });
  };
  "sending more than is received shares the buffer"_test = []() {
    hal::gnu_linux::i2c bus(path, { .slack = 2s });
    std::array<hal::byte, 4> const out{ 0x10, 0xDE, 0xAD, 0x01 };
    std::array<hal::byte, 2> in{};
    // The emulated EEPROM carries on after the last byte written
    bus.transaction(0x50, { out }, { in });
    std::println("{::x}", in);
    expect(in == std::array<hal::byte, 2>{ 0xBE, 0xEF });
  };
  "the longest read"_test = []() {
    hal::gnu_linux::i2c bus(path, { .slack = 2s });
    std::array<hal::byte, 1> const start{ 0x10 };
    std::vector<hal::byte> in(8'192);
    bus.transaction(0x50, { start }, { in });
    // The EEPROM has 256 bytes, and starts over after the last
    std::array<hal::byte, 5> const expected{ 0xDE, 0xAD, 0x01, 0xBE, 0xEF };
    bool same = true;
    for (std::size_t i = 0; i < in.size(); i += 256) {
      same = same and std::ranges::equal(std::span(in).subspan(i, 5), expected);
    }
    expect(same);
    std::println("longest read {}", same);
  };
  "nothing to do"_test = []() {
    hal::gnu_linux::i2c bus(path);
    expect(nothrow([&]() { bus.transaction(0x20, {}, {}); }));
  };
  "too long throws"_test = []() {
    hal::gnu_linux::i2c bus(path);
    std::vector<hal::byte> const data(8'193);
    expect(throws<hal::message_size>(
      [&]() { bus.transaction(0x50, { data }, {}); }));
  };
  std::println("I2C CHECKS DONE");
}
