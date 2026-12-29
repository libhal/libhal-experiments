// hal::divide benchmark for libhal/libhal-util#147: the run-time
// hal::divide<Mode, T>({ .num, .den }) against the new constant-denominator
// hal::divide<Mode, Denominator>(value), with plain `/` as a reference.
//
// Each workload divides 64 numerators. Under QEMU, mark_start()/mark_stop()
// bracket each workload for the instruction counting plugin. On hardware,
// DWT cycle counts go into bench_results for run_hw.py.
#include <array>
#include <cstddef>
#include <cstdint>

#include "divide.hpp"

using i32 = std::int32_t;
using u32 = std::uint32_t;
using i64 = std::int64_t;
using u64 = std::uint64_t;
using hal::rounding;

extern "C" void test_print(char const* p_text);

namespace {
constexpr std::size_t samples = 64;

// Inputs, filled at startup so nothing folds at compile time
std::array<i64, samples> small{};  // ±360,000,000: an angle in microdegrees
std::array<i64, samples> large{};  // ±10^15: past 32 bits, like a running total
std::array<i32, samples> small32{};
i64 volatile opaque_10k = 10'000;  // a denominator the compiler can't see
}  // namespace

extern "C" {
[[gnu::used]] std::array<i64, samples> out64{};
[[gnu::used]] std::array<i32, samples> out32{};
}

#define BENCH [[gnu::noinline]] [[gnu::used]] void

// ---- numerators that fit in 32 bits, ÷ 10,000 -------------------------------
BENCH small_operator()
{
  for (std::size_t k = 0; k < samples; k++) {
    out64[k] = small[k] / 10'000;
  }
}
BENCH small_runtime_round()
{
  for (std::size_t k = 0; k < samples; k++) {
    out64[k] = hal::divide<rounding::round, i64>({ .num = small[k], .den = 10'000 });
  }
}
BENCH small_runtime_round_opaque()
{
  i64 const den = opaque_10k;
  for (std::size_t k = 0; k < samples; k++) {
    out64[k] = hal::divide<rounding::round, i64>({ .num = small[k], .den = den });
  }
}
BENCH small_constant_round()
{
  for (std::size_t k = 0; k < samples; k++) {
    out64[k] = hal::divide<rounding::round, 10'000>(small[k]);
  }
}
BENCH small_runtime_floor()
{
  for (std::size_t k = 0; k < samples; k++) {
    out64[k] = hal::divide<rounding::floor, i64>({ .num = small[k], .den = 10'000 });
  }
}
BENCH small_constant_floor()
{
  for (std::size_t k = 0; k < samples; k++) {
    out64[k] = hal::divide<rounding::floor, 10'000>(small[k]);
  }
}
BENCH small_fast_round()
{
  for (std::size_t k = 0; k < samples; k++) {
    out64[k] = hal::divide_fast<rounding::round, 10'000>(small[k]);
  }
}
BENCH small_fast_floor()
{
  for (std::size_t k = 0; k < samples; k++) {
    out64[k] = hal::divide_fast<rounding::floor, 10'000>(small[k]);
  }
}

// ---- numerators past 32 bits, ÷ 10,000 -------------------------------------
BENCH large_operator()
{
  for (std::size_t k = 0; k < samples; k++) {
    out64[k] = large[k] / 10'000;
  }
}
BENCH large_runtime_round()
{
  for (std::size_t k = 0; k < samples; k++) {
    out64[k] = hal::divide<rounding::round, i64>({ .num = large[k], .den = 10'000 });
  }
}
BENCH large_constant_round()
{
  for (std::size_t k = 0; k < samples; k++) {
    out64[k] = hal::divide<rounding::round, 10'000>(large[k]);
  }
}
BENCH large_fast_round()
{
  for (std::size_t k = 0; k < samples; k++) {
    out64[k] = hal::divide_fast<rounding::round, 10'000>(large[k]);
  }
}

// ---- ÷ 1,000,000 (micro units to base units) --------------------------------
BENCH million_runtime_round()
{
  for (std::size_t k = 0; k < samples; k++) {
    out64[k] = hal::divide<rounding::round, i64>({ .num = small[k], .den = 1'000'000 });
  }
}
BENCH million_constant_round()
{
  for (std::size_t k = 0; k < samples; k++) {
    out64[k] = hal::divide<rounding::round, 1'000'000>(small[k]);
  }
}
BENCH million_fast_round()
{
  for (std::size_t k = 0; k < samples; k++) {
    out64[k] = hal::divide_fast<rounding::round, 1'000'000>(small[k]);
  }
}

// ---- reference: the same divide on i32 --------------------------------------
BENCH i32_runtime_round()
{
  for (std::size_t k = 0; k < samples; k++) {
    out32[k] = hal::divide<rounding::round, i32>({ .num = small32[k], .den = 10'000 });
  }
}

BENCH baseline() {}

// ---- harness ---------------------------------------------------------------
struct workload
{
  char const* name;
  void (*run)();
};

// clang-format off
constexpr std::array workloads{
  workload{ "baseline", baseline },
  workload{ "small/operator", small_operator },
  workload{ "small/runtime_round", small_runtime_round },
  workload{ "small/runtime_round_opaque", small_runtime_round_opaque },
  workload{ "small/constant_round", small_constant_round },
  workload{ "small/runtime_floor", small_runtime_floor },
  workload{ "small/constant_floor", small_constant_floor },
  workload{ "small/fast_round", small_fast_round },
  workload{ "small/fast_floor", small_fast_floor },
  workload{ "large/operator", large_operator },
  workload{ "large/runtime_round", large_runtime_round },
  workload{ "large/constant_round", large_constant_round },
  workload{ "large/fast_round", large_fast_round },
  workload{ "million/runtime_round", million_runtime_round },
  workload{ "million/constant_round", million_constant_round },
  workload{ "million/fast_round", million_fast_round },
  workload{ "i32/runtime_round", i32_runtime_round },
};
// clang-format on

struct result
{
  u32 min;
  u32 max;
};

extern "C" {
[[gnu::used]] u32 volatile bench_done = 0;
[[gnu::used]] u32 volatile bench_clock_mhz = 0;
[[gnu::used]] u32 bench_count = workloads.size();
[[gnu::used]] std::array<result, workloads.size()> bench_results{};
[[gnu::noinline, gnu::used]] void mark_start()
{
  asm volatile("" ::: "memory");
}
[[gnu::noinline, gnu::used]] void mark_stop()
{
  asm volatile("" ::: "memory");
}
}

namespace {
void fill_inputs()
{
  u32 state = 0x1234'5678;
  auto next = [&state]() {
    state = (state * 1'664'525U) + 1'013'904'223U;
    return state;
  };
  for (std::size_t k = 0; k < samples; k++) {
    small[k] = static_cast<i64>(next() % 720'000'001U) - 360'000'000;
    small32[k] = static_cast<i32>(small[k]);
    u64 const wide = (u64{ next() } << 32U) | next();
    large[k] = static_cast<i64>(wide % 2'000'000'000'000'001ULL) -
               1'000'000'000'000'000LL;
  }
}

#if defined(BENCH_DWT)
u32 cycles()
{
  return *reinterpret_cast<u32 volatile*>(0xE000'1004);
}
void start_cycle_counter()
{
  *reinterpret_cast<u32 volatile*>(0xE000'EDFC) |= (1U << 24U);
  *reinterpret_cast<u32 volatile*>(0xE000'1000) |= 1U;
}
// 72 MHz from the 8 MHz crystal × 9, 2 flash wait states
void set_clock_to_72mhz()
{
  auto& rcc_cr = *reinterpret_cast<u32 volatile*>(0x4002'1000);
  auto& rcc_cfgr = *reinterpret_cast<u32 volatile*>(0x4002'1004);
  auto& flash_acr = *reinterpret_cast<u32 volatile*>(0x4002'2000);
  rcc_cr = rcc_cr | (1U << 16U);
  while ((rcc_cr & (1U << 17U)) == 0) {
  }
  flash_acr = (flash_acr & ~0b111U) | 0b010U;
  rcc_cfgr = (1U << 16U) | (0b0111U << 18U) | (0b100U << 8U);
  rcc_cr = rcc_cr | (1U << 24U);
  while ((rcc_cr & (1U << 25U)) == 0) {
  }
  rcc_cfgr = rcc_cfgr | 0b10U;
  while ((rcc_cfgr & (0b11U << 2U)) != (0b10U << 2U)) {
  }
}
#endif

// Every variant must agree with the run-time divide before timing means
// anything; a mismatch parks the core here and the runner reports it.
bool results_agree()
{
  for (std::size_t k = 0; k < samples; k++) {
    if (hal::divide<rounding::round, 10'000>(small[k]) !=
        hal::divide<rounding::round, i64>({ .num = small[k], .den = 10'000 })) {
      return false;
    }
    if (hal::divide<rounding::round, 10'000>(large[k]) !=
        hal::divide<rounding::round, i64>({ .num = large[k], .den = 10'000 })) {
      return false;
    }
    if (hal::divide<rounding::floor, 10'000>(small[k]) !=
        hal::divide<rounding::floor, i64>({ .num = small[k], .den = 10'000 })) {
      return false;
    }
    if (hal::divide_fast<rounding::round, 10'000>(small[k]) !=
        hal::divide<rounding::round, i64>({ .num = small[k], .den = 10'000 })) {
      return false;
    }
    if (hal::divide_fast<rounding::round, 10'000>(large[k]) !=
        hal::divide<rounding::round, i64>({ .num = large[k], .den = 10'000 })) {
      return false;
    }
    if (hal::divide_fast<rounding::floor, 10'000>(small[k]) !=
        hal::divide<rounding::floor, i64>({ .num = small[k], .den = 10'000 })) {
      return false;
    }
    if (hal::divide_fast<rounding::round, 1'000'000>(small[k]) !=
        hal::divide<rounding::round, i64>({ .num = small[k], .den = 1'000'000 })) {
      return false;
    }
  }
  return true;
}
}  // namespace

int main()
{
  fill_inputs();
  if (not results_agree()) {
    bench_done = 0xBAD0'BAD0;
    test_print("bench: MISMATCH\n");
    while (true) {
    }
  }
#if defined(BENCH_DWT)
#if BENCH_CLOCK_MHZ == 72
  set_clock_to_72mhz();
#endif
  bench_clock_mhz = BENCH_CLOCK_MHZ;
  start_cycle_counter();
  for (std::size_t i = 0; i < workloads.size(); i++) {
    result entry{ .min = ~0U, .max = 0 };
    for (int run = 0; run < 8; run++) {
      u32 const start = cycles();
      workloads[i].run();
      u32 const elapsed = cycles() - start;
      entry.min = (elapsed < entry.min) ? elapsed : entry.min;
      entry.max = (elapsed > entry.max) ? elapsed : entry.max;
    }
    bench_results[i] = entry;
  }
  bench_done = 0xB0BA'CAFE;
  while (true) {
  }
#else
  for (auto const& w : workloads) {
    mark_start();
    w.run();
    mark_stop();
  }
  test_print("bench: done\n");
#endif
  return 0;
}
