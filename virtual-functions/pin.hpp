#pragma once
#include <stdint.h>
struct output_pin {
#if NVI
  void level(bool v) { driver_level(v); }
  virtual ~output_pin() = default;
private:
  virtual void driver_level(bool) = 0;
#define PIMPL driver_level
#else
  virtual void level(bool) = 0;
  virtual ~output_pin() = default;
#define PIMPL level
#endif
};
struct hw_pin final : output_pin { uint32_t volatile* reg; uint32_t mask; hw_pin(uint32_t volatile* r, uint32_t m); void PIMPL(bool) override; };
struct other_pin final : output_pin { uint32_t volatile* reg; other_pin(uint32_t volatile* r); void PIMPL(bool) override; };
template<class Pin> struct inverted_ref { Pin* pin; explicit inverted_ref(Pin& p) : pin(&p) {} void level(bool v) { pin->level(!v); } };
template<class Pin> struct inverted_value { Pin pin; explicit inverted_value(uint32_t volatile* r, uint32_t m) : pin(r, m) {} void level(bool v) { pin.level(!v); } };
hw_pin& board_pin();
output_pin& board_other();
