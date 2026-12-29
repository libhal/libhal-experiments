#include "sensor.hpp"
int64_t volatile sink;
template<class I> [[gnu::always_inline]] inline void use(I& s) { s.range(1); auto a = s.accel(); auto g = s.gyro(); sink = a.x + a.y + a.z; sink = g.x + g.y + g.z; sink = s.temperature(); sink = s.ok; }
extern "C" [[noreturn]] void _start() {
#ifdef TEMPLATE
  imu<hw_i2c> one(board_hw(), 0x68);
#if N == 2
  imu<soft_i2c> two(board_soft(), 0x69);
#endif
#else
  imu one(board_hw(), 0x68);
#if N == 2
  imu two(board_soft(), 0x69);
#endif
#endif
  for (;;) { use(one);
#if N == 2
    use(two);
#endif
  } }
