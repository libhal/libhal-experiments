#include "pin.hpp"
[[gnu::noinline, gnu::used]] void probe_interface(output_pin& p) { p.level(false); }
[[gnu::noinline, gnu::used]] void probe_wrapper_ref(inverted_ref<hw_pin>& p) { p.level(true); }
[[gnu::noinline, gnu::used]] void probe_concrete(hw_pin& p) { p.level(false); }
[[gnu::noinline, gnu::used]] void probe_local_value() { inverted_value<hw_pin> p((uint32_t volatile*)0x40010C00, 2); p.level(true); p.level(false); }
[[gnu::noinline, gnu::used]] void probe_board_getter() { inverted_ref<hw_pin> p(board_pin()); p.level(true); }
extern "C" [[noreturn]] void _start() { static inverted_ref<hw_pin> w(board_pin()); probe_board_getter();
#if TWO
  probe_interface(board_other());
#endif
  for (;;) { probe_interface(board_pin()); probe_wrapper_ref(w); probe_concrete(board_pin()); probe_local_value(); } }
