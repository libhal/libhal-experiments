// Host check: divide_fast matches the run-time divide in every mode, around
// the 32-bit boundary, at the type's ends, and for pseudo-random values.
#include <cstdio>
#include <limits>
#include "divide.hpp"
using hal::rounding;
using i64 = std::int64_t;
using u64 = std::uint64_t;
static int failures = 0;
template<rounding M, auto D, typename T> void check(T n)
{
  T const want = hal::divide<M, T>({ .num = n, .den = static_cast<T>(D) });
  T const got = hal::divide_fast<M, D>(n);
  if (want != got && failures++ < 10) {
    std::printf("mismatch D=%llu n=%lld want=%lld got=%lld\n", (unsigned long long)D, (long long)n, (long long)want, (long long)got);
  }
}
template<auto D, typename T> void check_all(T n)
{
  check<rounding::floor, D>(n);
  check<rounding::ceil, D>(n);
  check<rounding::round, D>(n);
}
template<auto D, typename T> void sweep()
{
  std::uint64_t state = 0x1234'5678'9ABC'DEF0;
  auto next = [&] { state = state * 6364136223846793005ULL + 1442695040888963407ULL; return state; };
  for (u64 base : { u64{ 0 }, u64{ 0xFFFF'FFFF }, u64{ 0x1'0000'0000 }, u64(D), u64(D) * 2 }) {
    for (int delta = -3000; delta <= 3000; delta++) {
      u64 const v = base + static_cast<u64>(static_cast<i64>(delta));
      check_all<D>(static_cast<T>(v));
      if constexpr (std::is_signed_v<T>) check_all<D>(static_cast<T>(0 - v));
    }
  }
  check_all<D>(std::numeric_limits<T>::min());
  check_all<D>(std::numeric_limits<T>::max());
  for (int k = 0; k < 200'000; k++) {
    u64 const r = next();
    check_all<D>(static_cast<T>(r));
    check_all<D>(static_cast<T>(r >> (r % 64)));
  }
}
int main()
{
  sweep<1, i64>(); sweep<3, i64>(); sweep<10'000, i64>(); sweep<1'000'000, i64>();
  sweep<0xFFFF'FFFFLL, i64>(); sweep<0x1'0000'0001LL, i64>(); sweep<999'999'999'989LL, i64>();
  sweep<std::numeric_limits<i64>::max(), i64>();
  sweep<3ULL, u64>(); sweep<10'000ULL, u64>(); sweep<(1ULL << 63) - 1, u64>();
  std::printf("%s (%d mismatches)\n", failures ? "FAIL" : "PASS", failures);
  return failures != 0;
}
