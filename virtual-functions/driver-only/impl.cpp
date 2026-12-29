#include "iface.hpp"
hw_i2c::hw_i2c(uint32_t volatile* r) : regs(r) { regs[0] = 1; }
soft_i2c::soft_i2c(uint32_t volatile* r) : regs(r) { regs[3] = 7; }
[[gnu::noinline]] void hw_i2c::IMPL(uint8_t a, uint8_t const* w, size_t wn, uint8_t* r, size_t rn) {
  regs[1] = a; while (wn--) { regs[2] = *w++; while (!(regs[4] & 1)); } while (rn--) { while (!(regs[4] & 2)); *r++ = regs[2]; } }
[[gnu::noinline]] void soft_i2c::IMPL(uint8_t a, uint8_t const* w, size_t wn, uint8_t* r, size_t rn) {
  for (int i = 0; i < 8; i++) regs[0] = (a >> i) & 1;
  while (wn--) { for (int i = 7; i >= 0; i--) { regs[0] = (*w >> i) & 1; regs[1] = 1; regs[1] = 0; } w++; }
  while (rn--) { uint8_t v = 0; for (int i = 0; i < 8; i++) { regs[1] = 1; v = (v << 1) | (regs[2] & 1); regs[1] = 0; } *r++ = v; } }
hw_i2c& board_hw() { static hw_i2c b((uint32_t volatile*)0x40005400); return b; }
soft_i2c& board_soft() { static soft_i2c b((uint32_t volatile*)0x40010800); return b; }
