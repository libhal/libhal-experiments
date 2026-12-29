#pragma once
#include "iface.hpp"
struct vec { int64_t x, y, z; };
#ifdef TEMPLATE
#define HEAD template<class Bus> [[gnu::noinline]]
#define CLS imu<Bus>
template<class Bus>
#else
#define HEAD [[gnu::noinline]]
#define CLS imu
using Bus = i2c;
#endif
class imu { public:
  explicit imu(Bus& b, uint8_t a);
  vec accel(); vec gyro(); int64_t temperature(); void range(uint8_t r); bool ok = false;
private:
  void select(uint8_t b); void write(uint8_t r, uint8_t v); void modify(uint8_t r, uint8_t m, uint8_t v);
  vec read_vec(uint8_t r, int64_t num, int shift);
  Bus* bus; uint8_t addr; uint8_t m_range = 0; };
#define SENSOR_BODY \
HEAD CLS::imu(Bus& b, uint8_t a) : bus(&b), addr(a) { uint8_t r = 0, id = 0; select(0); bus->transaction(addr, &r, 1, &id, 1); ok = id == 0xEA; \
  write(6, 0x80); write(6, 1); write(7, 0); select(2); write(0, 7); modify(1, 0x3F, 0x19); write(0x10, 0); write(0x11, 10); modify(0x14, 0x3F, 0x19); select(0); } \
HEAD void CLS::select(uint8_t b) { write(0x7F, uint8_t(b << 4)); } \
HEAD void CLS::write(uint8_t r, uint8_t v) { uint8_t d[2] = { r, v }; bus->transaction(addr, d, 2, nullptr, 0); } \
HEAD void CLS::modify(uint8_t r, uint8_t m, uint8_t v) { uint8_t c = 0; bus->transaction(addr, &r, 1, &c, 1); write(r, uint8_t((c & ~m) | (v & m))); } \
HEAD vec CLS::read_vec(uint8_t r, int64_t num, int s) { uint8_t d[6]; bus->transaction(addr, &r, 1, d, 6); auto c = [&](int i) { return ((int64_t)(int16_t)(d[i] << 8 | d[i + 1]) * num) >> s; }; return { c(0), c(2), c(4) }; } \
HEAD vec CLS::accel() { return read_vec(0x2D, 9806650LL << m_range, 14); } \
HEAD vec CLS::gyro() { return read_vec(0x33, 250000000LL << m_range, 15); } \
HEAD int64_t CLS::temperature() { uint8_t r = 0x39, d[2]; bus->transaction(addr, &r, 1, d, 2); int16_t v = (int16_t)(d[0] << 8 | d[1]); return (int64_t)v * 2995177LL / 1000 + 294150000LL; } \
HEAD void CLS::range(uint8_t r) { m_range = r & 3; select(2); modify(0x14, 6, uint8_t(m_range << 1)); modify(1, 6, uint8_t(m_range << 1)); select(0); }
#ifdef TEMPLATE
SENSOR_BODY
#endif
