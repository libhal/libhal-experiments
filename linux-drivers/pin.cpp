#include <boost/ut.hpp>

import std;

import hal;
import hal.gnu_linux;

// hw_pin <chip> <folder of the chip's simulated pins>
int main(int p_count, char const** p_arguments)
{
  using namespace boost::ut;
  using hal::gnu_linux::input_pin;
  using hal::gnu_linux::output_pin;
  if (p_count != 3) {
    return 0;
  }
  static std::string const chip = p_arguments[1];
  static std::string const folder = p_arguments[2];
  // What a voltmeter would show, and what an outside circuit drives
  static auto const value = [](int p_pin) {
    std::ifstream file(std::format("{}/sim_gpio{}/value", folder, p_pin));
    int level = -1;
    file >> level;
    return level;
  };
  static auto const pull = [](int p_pin, char const* p_direction) {
    std::ofstream(std::format("{}/sim_gpio{}/pull", folder, p_pin))
      << p_direction;
  };

  "output starts at the pin's level"_test = []() {
    pull(0, "pull-up");
    pull(1, "pull-down");
    output_pin high(chip, 0);
    output_pin low(chip, 1);
    expect(that % 1 == value(0));
    expect(that % 0 == value(1));
    expect(high.level());
    expect(not low.level());
  };
  "output drives the pin, and configure keeps the level"_test = []() {
    output_pin pin(chip, 2);
    for (bool const level : { true, false, true }) {
      pin.level(level);
      expect(that % int{ level } == value(2));
      expect(level == pin.level());
      pin.configure({ .resistor = hal::pin_resistor::none });
      expect(that % int{ level } == value(2));
      pin.configure({ .open_drain = true });
      expect(level == pin.level());
      pin.configure({});
      expect(that % int{ level } == value(2));
    }
  };
  "open drain reads another device holding the pin low"_test = []() {
    output_pin pin(chip, 5);
    pin.configure({ .open_drain = true });
    pin.level(true);
    // The pull stands for the bus's resistor, and then for another device
    pull(5, "pull-up");
    expect(pin.level());
    pull(5, "pull-down");
    expect(not pin.level());
    pull(5, "pull-up");
    expect(pin.level());
    pin.level(false);
    expect(not pin.level());
    expect(that % 0 == value(5));
  };
  "input reads the pin and its resistor"_test = []() {
    input_pin pin(chip, 3);
    expect(pin.level());
    pin.configure({ .resistor = hal::pin_resistor::pull_down });
    expect(not pin.level());
    pull(3, "pull-up");
    expect(pin.level());
    pull(3, "pull-down");
    expect(not pin.level());
  };
  "a pin that's in use throws"_test = []() {
    output_pin const pin(chip, 4);
    expect(throws<hal::device_or_resource_busy>(
      []() { input_pin(chip, 4); }));
  };
  "a pin is free again after its driver is gone"_test = []() {
    for (int i = 0; i < 3; i++) {
      expect(nothrow([]() { output_pin(chip, 4); }));
    }
  };
  "a pin that the chip doesn't have throws"_test = []() {
    expect(
      throws<hal::argument_out_of_domain>([]() { input_pin(chip, 99); }));
  };
  std::println("PIN CHECKS DONE");
}
