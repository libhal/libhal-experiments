module arm_mcu_demos;

import std;
import hal;
import hal.util;
import hal.arm_mcu;
import hal.arm_mcu.stm32f1;

using namespace std::chrono_literals;

// Sends one alternating-bit frame per baud rate in loop back mode, and copies
// the level of CAN TX (PB9) to PA5 (analyzer channel D10) while it goes out.
void application()
{
  using can = hal::stm32f1::can;
  auto console = resources::console();
  static hal::no_op_lock lock;
  can can1(lock,
           { .pins = hal::stm32f1::can_pins::pb9_pb8, .loop_back = true });
  can::bus_manager bus_manager(can1);
  std::array<hal::can_message, 4> buffer{};
  can::transceiver transceiver(can1, buffer);

  hal::stm32f1::output_pin mirror({ .port = 'A', .pin = 5 });
  mirror.level(true);
  auto* const port_b_input =
    reinterpret_cast<hal::u32 volatile*>(0x4001'0C08);
  auto* const port_a_set_reset =
    reinterpret_cast<hal::u32 volatile*>(0x4001'0810);

  hal::can_message message{ .id = 0x555, .length = 8 };
  message.payload.fill(0x55);

  for (hal::u32 const rate :
       { 100'000U, 125'000U, 250'000U, 500'000U, 1'000'000U }) {
    bus_manager.baud_rate(rate);
    hal::sleep_for(20ms);
    {
      hal::cortex_m::interrupt_mask_guard const no_interrupts;
      transceiver.send(message);
      for (int i = 0; i < 15'000; i++) {
        auto const high = (*port_b_input >> 9U) & 1U;
        *port_a_set_reset = high != 0 ? (1U << 5U) : (1U << 21U);
      }
    }
    hal::sleep_for(20ms);
    hal::print<96>(
      *console,
      "requested %u, driver reports %u\n",
      static_cast<unsigned>(rate),
      static_cast<unsigned>(
        transceiver.baud_rate().numerical_value_in(hal::hertz::unit)));
  }
  hal::write(*console, "done\n");
  while (true) {
    hal::sleep_for(1s);
  }
}
