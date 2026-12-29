#pragma once
#include <stdint.h>
#ifdef PUB_AI
#define PA [[gnu::always_inline]] inline
#else
#define PA
#endif
#ifdef VIRT_AI
#define VA [[gnu::always_inline]] inline
#else
#define VA
#endif
struct output_pin {
#ifdef DEDUCE
  template<class Self> void level(this Self& self, bool v) { self.driver_level(v); }
#else
  PA void level(bool v) { driver_level(v); }
#endif
  virtual ~output_pin() = default;
#ifndef DEDUCE
private:
#endif
  virtual void driver_level(bool) = 0;
};
struct hw_pin final : output_pin { uint32_t volatile* reg; uint32_t mask; hw_pin(uint32_t volatile* r, uint32_t m);
#ifdef REDECLARE
  void level(bool v) { driver_level(v); }
#endif
#ifndef DEDUCE
private:
#endif
#ifdef VIRT_AI
  VA void driver_level(bool v) override { reg[4] = v ? mask : mask << 16; }
#else
  void driver_level(bool) override;
#endif
};
struct other_pin final : output_pin { uint32_t volatile* reg; other_pin(uint32_t volatile* r); void driver_level(bool) override; };
template<class Pin> struct inverted_ref { Pin* pin; explicit inverted_ref(Pin& p) : pin(&p) {} void level(bool v) { pin->level(!v); } };
hw_pin& board_pin(); output_pin& board_other();
