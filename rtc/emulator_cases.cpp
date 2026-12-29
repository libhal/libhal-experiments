module arm_mcu_demos;
import std;
import hal;
import hal.util;
import hal.arm_mcu;
using namespace mp_units::si::unit_symbols;
namespace f1 = hal::stm32f1;
#define CASE(name, ...)                                                       \
  extern "C" [[gnu::used, gnu::noinline, gnu::retain]] void name()            \
  {                                                                           \
    f1::configure_clocks(f1::clock_tree{ __VA_ARGS__ });                      \
  }
CASE(case_defaults, .high_speed_external = 0 * Hz)
CASE(case_crystal,
     .low_speed_external = 32'768 * Hz,
     .rtc = { .enable = true, .source = f1::rtc_source::low_speed_external })
CASE(case_internal,
     .rtc = { .enable = true, .source = f1::rtc_source::low_speed_internal })
CASE(case_hse128,
     .high_speed_external = 8 * MHz,
     .rtc = { .enable = true,
              .source = f1::rtc_source::high_speed_external_divided_by_128 })
void application() { case_defaults(); }
