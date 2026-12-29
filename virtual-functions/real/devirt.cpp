module arm_mcu_demos;

import std;

import hal;
import hal.arm_mcu;

using interface = hal::output_pin;
using concrete = hal::stm32f1::output_pin;  // final

// A template that knows the concrete type of the pin
template<class Pin>
struct inverted
{
  Pin* pin;
  void level(bool p_high)
  {
    pin->level(not p_high);
  }
};

[[gnu::noinline, gnu::used]] void probe_interface(interface& p_pin)
{
  p_pin.level(true);
}

[[gnu::noinline, gnu::used]] void probe_concrete(concrete& p_pin)
{
  p_pin.level(false);
}

[[gnu::noinline, gnu::used]] void probe_template(inverted<concrete>& p_pin)
{
  p_pin.level(true);
}

[[gnu::noinline, gnu::used]] void probe_created_here()
{
  concrete pin(hal::stm32f1::pin{ .port = 'B', .pin = 7 });
  pin.level(true);
  pin.level(false);
}

void application()
{
  static concrete pin(hal::stm32f1::pin{ .port = 'B', .pin = 6 });
  static inverted<concrete> wrapper{ &pin };
  probe_created_here();
  while (true) {
    probe_interface(*resources::status_led());
    probe_concrete(pin);
    probe_template(wrapper);
  }
}
