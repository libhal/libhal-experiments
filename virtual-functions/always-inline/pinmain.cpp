#include "pin.hpp"
#define PROBE [[gnu::noinline, gnu::used]]
PROBE void probe_interface(output_pin& p) { p.level(false); }
PROBE void probe_concrete(hw_pin& p) { p.level(false); }
PROBE void probe_template(inverted_ref<hw_pin>& p) { p.level(true); }
PROBE void probe_local() { hw_pin p((uint32_t volatile*)0x40010C00, 2); p.level(true); p.level(false); }
extern "C" [[noreturn]] void _start() { static inverted_ref<hw_pin> w(board_pin()); probe_interface(board_other());
  for (;;) { probe_interface(board_pin()); probe_concrete(board_pin()); probe_template(w); probe_local(); } }
