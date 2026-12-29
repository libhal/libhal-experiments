#pragma once
#include <stdint.h>
#include <stddef.h>
// NVI=1: like libhal, a public non-virtual function that calls a private virtual one
struct i2c {
#if NVI
  void transaction(uint8_t a, uint8_t const* w, size_t wn, uint8_t* r, size_t rn) { driver_transaction(a, w, wn, r, rn); }
  virtual ~i2c() = default;
private:
  virtual void driver_transaction(uint8_t, uint8_t const*, size_t, uint8_t*, size_t) = 0;
#else
  virtual void transaction(uint8_t, uint8_t const*, size_t, uint8_t*, size_t) = 0;
  virtual ~i2c() = default;
#endif
};
#if NVI
#define IMPL driver_transaction
#else
#define IMPL transaction
#endif
struct hw_i2c final : i2c {
  uint32_t volatile* regs;
  hw_i2c(uint32_t volatile* r);
  void IMPL(uint8_t, uint8_t const*, size_t, uint8_t*, size_t) override;
};
struct soft_i2c final : i2c {
  uint32_t volatile* regs;
  soft_i2c(uint32_t volatile* r);
  void IMPL(uint8_t, uint8_t const*, size_t, uint8_t*, size_t) override;
};
hw_i2c& board_hw();
soft_i2c& board_soft();
