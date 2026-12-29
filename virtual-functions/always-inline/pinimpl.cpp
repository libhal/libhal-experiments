#include "pin.hpp"
hw_pin::hw_pin(uint32_t volatile* r, uint32_t m) : reg(r), mask(m) { reg[0] = m; }
#ifndef VIRT_AI
void hw_pin::driver_level(bool v) { reg[4] = v ? mask : mask << 16; }
#endif
other_pin::other_pin(uint32_t volatile* r) : reg(r) {}
void other_pin::driver_level(bool v) { for (int i = 0; i < 8; i++) reg[1] = v; }
hw_pin& board_pin() { static hw_pin p((uint32_t volatile*)0x40010800, 1u << 5); return p; }
output_pin& board_other() { static other_pin p((uint32_t volatile*)0x40005400); return p; }
