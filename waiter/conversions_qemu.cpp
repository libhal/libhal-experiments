#include "divide.hpp"
#include "fast.hpp"
using hal::rounding;
constexpr u64 billion = 1'000'000'000;
extern "C" void test_print(char const*);
extern "C" { [[gnu::used]] u64 volatile out;
[[gnu::noinline, gnu::used]] void mark_start() { asm volatile("" ::: "memory"); }
[[gnu::noinline, gnu::used]] void mark_stop() { asm volatile("" ::: "memory"); } }
#define FN [[gnu::noinline]] u64
FN nothing(u32, u64 c) { return c; }
FN duration_old(u32 f, u64 c) { u64 const g = f; u64 const s = c / g; u64 const r = c % g; return (s * billion) + (((r * billion) + (g - 1)) / g); }
FN duration_new(u32 f, u64 c) { auto const [s, r] = divide_by_u32({ .num = c, .den = f }); return (s * billion) + divide_by_u32({ .num = (r * billion) + (f - 1), .den = f }).quotient; }
FN cycles_old(u32 f, u64 t) { u64 const s = t / billion; u64 const r = t % billion; return (s * f) + hal::divide<rounding::ceil, u64>({ .num = r * f, .den = billion }); }
FN cycles_new(u32 f, u64 t) { u64 const s = hal::divide<rounding::floor, billion>(t); u64 const r = t - (s * billion); return (s * f) + hal::divide<rounding::ceil, billion>(r * f); }
int main() {
  u32 volatile source = 48'000'000; u32 const f = source; bool same = true;
  for (u64 us : { 100ULL, 10'000'000ULL, 86'400'000'123ULL }) {
    u64 volatile vc = us * 48; u64 volatile vt = us * 1000; u64 const c = vc, t = vt;
    auto run = [&](auto fn, u64 v) { mark_start(); u64 const r = fn(f, v); mark_stop(); out = r; return r; };
    run(nothing, c); u64 a = run(duration_old, c); u64 b = run(duration_new, c); u64 d = run(cycles_old, t); u64 e = run(cycles_new, t);
    same = same and a == b and d == e and a == t and d == c;
  }
  test_print(same ? "bench: done\n" : "bench: MISMATCH\n");
}
