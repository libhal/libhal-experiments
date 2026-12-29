// Sensor number representations on Cortex-M: i32 micro units, i32 milli
// units, i64 micro units, float base units, and two accumulators (an i64 sum
// of i32 readings, and a block floating point i32 with a shift).
//
// Each workload runs over N samples. Under QEMU, mark_start()/mark_stop()
// bracket each workload for the instruction counting plugin. On hardware,
// DWT cycle counts go into bench_results for run_hw.py.
#include <array>
#include <cstddef>
#include <cstdint>

using i32 = std::int32_t;
using u32 = std::uint32_t;
using i64 = std::int64_t;
using u64 = std::uint64_t;

extern "C" void test_print(char const* p_text);

namespace {
constexpr std::size_t samples = 64;

// Inputs, filled at startup so nothing folds at compile time
std::array<i32, samples> current_ua{};  // ±33 A
std::array<i32, samples> voltage_uv{};  // 12 V to 48 V
std::array<i32, samples> gyro_urad{};   // ±35 rad/s
std::array<i32, samples> current_ma{};
std::array<i32, samples> voltage_mv{};
std::array<i32, samples> gyro_mrad{};
std::array<i64, samples> current_ua64{};
std::array<i64, samples> voltage_uv64{};
std::array<i64, samples> gyro_urad64{};
std::array<float, samples> current_a{};
std::array<float, samples> voltage_v{};
std::array<float, samples> gyro_rad{};

i64 volatile sink64 = 0;
i32 volatile sink32 = 0;
float volatile sinkf = 0;
u32 volatile runtime_count = samples;
i32 volatile dt_us = 1000;   // a 1 kHz loop
float volatile dt_s = 0.001f;
i32 volatile gain_q16 = 66'191;     // 1.01 in Q16.16
i32 volatile gain_ppm = 1'010'000;  // 1.01 in ppm
i32 volatile offset = -1'234;
float volatile gain_f = 1.01f;
float volatile offset_f = -0.001234f;
}  // namespace

// Outputs, with external linkage so their stores stay
extern "C" {
[[gnu::used]] std::array<i32, samples> out32{};
[[gnu::used]] std::array<i64, samples> out64{};
[[gnu::used]] std::array<float, samples> outf{};
}

#define BENCH [[gnu::noinline]] [[gnu::used]] void

// ---- power: current × voltage ---------------------------------------------
BENCH power_i32_micro_wraps()
{
  for (std::size_t k = 0; k < samples; k++) {
    // Overflows for any real value; here only for its cost
    out32[k] = static_cast<i32>(static_cast<u32>(current_ua[k]) *
                                static_cast<u32>(voltage_uv[k]));
  }
}
BENCH power_i32_micro_widened()
{
  for (std::size_t k = 0; k < samples; k++) {
    out64[k] = static_cast<i64>(current_ua[k]) * voltage_uv[k];
  }
}
BENCH power_i32_milli()
{
  for (std::size_t k = 0; k < samples; k++) {
    out32[k] = current_ma[k] * voltage_mv[k];  // µW, fits up to 2,147 W
  }
}
BENCH power_i64_micro()
{
  for (std::size_t k = 0; k < samples; k++) {
    out64[k] = current_ua64[k] * voltage_uv64[k];
  }
}
BENCH power_float()
{
  for (std::size_t k = 0; k < samples; k++) {
    outf[k] = current_a[k] * voltage_v[k];
  }
}

// ---- sum of squares (the RMS loop) -----------------------------------------
BENCH squares_i32_micro_widened()
{
  u64 sum = 0;
  for (auto const x : current_ua) {
    sum += static_cast<u64>(static_cast<i64>(x) * x);
  }
  sink64 = static_cast<i64>(sum);
}
BENCH squares_i32_milli()
{
  i32 sum = 0;
  for (auto const x : current_ma) {
    sum += x * x;  // overflows past 46 A, and the sum sooner
  }
  sink32 = sum;
}
BENCH squares_i64_micro()
{
  i64 sum = 0;
  for (auto const x : current_ua64) {
    sum += x * x;
  }
  sink64 = sum;
}
BENCH squares_float()
{
  float sum = 0;
  for (auto const x : current_a) {
    sum += x * x;
  }
  sinkf = sum;
}

// ---- square root, once per RMS ---------------------------------------------
namespace {
u64 isqrt64(u64 p_value)
{
  u64 result = 0;
  u64 bit = u64{ 1 } << 62U;
  while (bit > p_value) {
    bit >>= 2U;
  }
  while (bit != 0) {
    if (p_value >= (result + bit)) {
      p_value -= (result + bit);
      result = (result >> 1U) + bit;
    } else {
      result >>= 1U;
    }
    bit >>= 2U;
  }
  return result;
}
u32 isqrt32(u32 p_value)
{
  u32 result = 0;
  u32 bit = u32{ 1 } << 30U;
  while (bit > p_value) {
    bit >>= 2U;
  }
  while (bit != 0) {
    if (p_value >= (result + bit)) {
      p_value -= (result + bit);
      result = (result >> 1U) + bit;
    } else {
      result >>= 1U;
    }
    bit >>= 2U;
  }
  return result;
}
}  // namespace
BENCH sqrt_i64()
{
  sink64 = static_cast<i64>(isqrt64(static_cast<u64>(sink64) | (u64{ 1 } << 50U)));
}
BENCH sqrt_i32()
{
  sink32 = static_cast<i32>(isqrt32(static_cast<u32>(sink32) | (1U << 30U)));
}
BENCH sqrt_float()
{
  sinkf = __builtin_sqrtf(sinkf + 1000.0f);
}

// ---- average: sum, then divide by a count known at run time ----------------
BENCH average_i32_micro()
{
  i32 sum = 0;
  for (auto const x : voltage_uv) {
    sum += x;  // overflows after 178 samples of 12 V
  }
  sink32 = sum / static_cast<i32>(runtime_count);
}
BENCH average_i32_micro_widened()
{
  i64 sum = 0;
  for (auto const x : voltage_uv) {
    sum += x;
  }
  sink64 = sum / static_cast<i32>(runtime_count);
}
BENCH average_i32_milli()
{
  i32 sum = 0;
  for (auto const x : voltage_mv) {
    sum += x;
  }
  sink32 = sum / static_cast<i32>(runtime_count);
}
BENCH average_i64_micro()
{
  i64 sum = 0;
  for (auto const x : voltage_uv64) {
    sum += x;
  }
  sink64 = sum / static_cast<i64>(runtime_count);
}
BENCH average_float()
{
  float sum = 0;
  for (auto const x : voltage_v) {
    sum += x;
  }
  sinkf = sum / static_cast<float>(runtime_count);
}

// ---- block floating point accumulator --------------------------------------
namespace {
/// An i32 total that drops its lowest bit whenever it would overflow, and
/// counts how many it dropped
struct shifted_total
{
  i32 mantissa = 0;
  u32 shift = 0;

  void add(i32 p_value)
  {
    p_value >>= shift;
    i32 sum = 0;
    if (__builtin_add_overflow(mantissa, p_value, &sum)) {
      mantissa = (mantissa >> 1) + (p_value >> 1);
      shift++;
    } else {
      mantissa = sum;
    }
  }
  [[nodiscard]] i64 value() const
  {
    return static_cast<i64>(mantissa) * (i64{ 1 } << shift);
  }
};
}  // namespace
BENCH average_shifted_total()
{
  shifted_total total;
  for (auto const x : voltage_uv) {
    total.add(x);
  }
  sink64 = total.value() / static_cast<i32>(runtime_count);
}

// ---- integration: rate × dt, accumulated (charge, heading) ----------------
BENCH integrate_i32_micro_widened()
{
  i64 total = 0;
  i32 const dt = dt_us;
  for (auto const x : gyro_urad) {
    total += static_cast<i64>(x) * dt;  // prad
  }
  sink64 = total;
}
BENCH integrate_i32_milli()
{
  i32 total = 0;
  i32 const dt = dt_us;
  for (auto const x : gyro_mrad) {
    total += x * dt;  // nrad: overflows past 2.1 rad of heading
  }
  sink32 = total;
}
BENCH integrate_i64_micro()
{
  i64 total = 0;
  i64 const dt = dt_us;
  for (auto const x : gyro_urad64) {
    total += x * dt;
  }
  sink64 = total;
}
BENCH integrate_float()
{
  float total = 0;
  float const dt = dt_s;
  for (auto const x : gyro_rad) {
    total += x * dt;
  }
  sinkf = total;
}
BENCH integrate_shifted_total()
{
  shifted_total total;
  i32 const dt = dt_us;
  for (auto const x : gyro_mrad) {
    total.add(x * dt);
  }
  sink64 = total.value();
}

// ---- micro to milli, rounded ------------------------------------------------
BENCH to_milli_i32()
{
  for (std::size_t k = 0; k < samples; k++) {
    auto const x = voltage_uv[k];
    out32[k] = ((x >= 0) ? (x + 500) : (x - 500)) / 1000;
  }
}
BENCH to_milli_i64()
{
  for (std::size_t k = 0; k < samples; k++) {
    auto const x = voltage_uv64[k];
    out64[k] = ((x >= 0) ? (x + 500) : (x - 500)) / 1000;
  }
}

// ---- integer reading to float base units -----------------------------------
BENCH to_float_i32()
{
  for (std::size_t k = 0; k < samples; k++) {
    outf[k] = static_cast<float>(voltage_uv[k]) * 1e-6f;
  }
}
BENCH to_float_i64()
{
  for (std::size_t k = 0; k < samples; k++) {
    outf[k] = static_cast<float>(voltage_uv64[k]) * 1e-6f;
  }
}

// ---- irrational factor: rad/s to rpm ----------------------------------------
BENCH to_rpm_i32()
{
  // µrad/s to milli-rpm: × 30/π / 1000 = × 1,312,445,329 / 2^37
  for (std::size_t k = 0; k < samples; k++) {
    out32[k] =
      static_cast<i32>((static_cast<i64>(gyro_urad[k]) * 1'312'445'329) >> 37);
  }
}
BENCH to_rpm_i64()
{
  for (std::size_t k = 0; k < samples; k++) {
    out64[k] = (gyro_urad64[k] * 1'312'445'329) >> 37;
  }
}
BENCH to_rpm_float()
{
  for (std::size_t k = 0; k < samples; k++) {
    outf[k] = gyro_rad[k] * 9.5492966f;
  }
}

// ---- calibration: gain × reading + offset ----------------------------------
BENCH calibrate_i32_q16()
{
  i32 const gain = gain_q16;
  i32 const off = offset;
  for (std::size_t k = 0; k < samples; k++) {
    out32[k] =
      static_cast<i32>((static_cast<i64>(current_ua[k]) * gain) >> 16) + off;
  }
}
BENCH calibrate_i32_ppm()
{
  i32 const gain = gain_ppm;
  i32 const off = offset;
  for (std::size_t k = 0; k < samples; k++) {
    out32[k] =
      static_cast<i32>((static_cast<i64>(current_ua[k]) * gain) / 1'000'000) +
      off;
  }
}
BENCH calibrate_i64_q16()
{
  i64 const gain = gain_q16;
  i64 const off = offset;
  for (std::size_t k = 0; k < samples; k++) {
    out64[k] = ((current_ua64[k] * gain) >> 16) + off;
  }
}
BENCH calibrate_float()
{
  float const gain = gain_f;
  float const off = offset_f;
  for (std::size_t k = 0; k < samples; k++) {
    outf[k] = (current_a[k] * gain) + off;
  }
}

// ---- division by a divisor known only at run time ---------------------------
namespace {
i32 volatile divisor32 = 7'919;
float volatile divisor_f = 7.919f;
}  // namespace
BENCH divide_i32()
{
  i32 const d = divisor32;
  for (std::size_t k = 0; k < samples; k++) {
    out32[k] = voltage_uv[k] / d;
  }
}
BENCH divide_i64_small()
{
  // Numerators that fit in 32 bits, like a single micro-unit reading
  i64 const d = divisor32;
  for (std::size_t k = 0; k < samples; k++) {
    out64[k] = voltage_uv64[k] / d;
  }
}
BENCH divide_i64_large()
{
  // Numerators past 32 bits, like a product (power in pW) or a running total
  i64 const d = divisor32;
  for (std::size_t k = 0; k < samples; k++) {
    out64[k] = (voltage_uv64[k] * 1'000'000) / d;
  }
}
BENCH divide_i64_large_by_large()
{
  // Both past 32 bits
  i64 const d = static_cast<i64>(divisor32) * 1'000'000'000;
  for (std::size_t k = 0; k < samples; k++) {
    out64[k] = (voltage_uv64[k] * 1'000'000'000'000) / d;
  }
}
BENCH divide_float()
{
  float const d = divisor_f;
  for (std::size_t k = 0; k < samples; k++) {
    outf[k] = voltage_v[k] / d;
  }
}
BENCH multiply_float_by_inverse()
{
  float const inverse = 1.0f / divisor_f;
  for (std::size_t k = 0; k < samples; k++) {
    outf[k] = voltage_v[k] * inverse;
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
  workload{ "power/i32_micro_wraps", power_i32_micro_wraps },
  workload{ "power/i32_micro_widened", power_i32_micro_widened },
  workload{ "power/i32_milli", power_i32_milli },
  workload{ "power/i64_micro", power_i64_micro },
  workload{ "power/float", power_float },
  workload{ "squares/i32_micro_widened", squares_i32_micro_widened },
  workload{ "squares/i32_milli", squares_i32_milli },
  workload{ "squares/i64_micro", squares_i64_micro },
  workload{ "squares/float", squares_float },
  workload{ "sqrt/i64", sqrt_i64 },
  workload{ "sqrt/i32", sqrt_i32 },
  workload{ "sqrt/float", sqrt_float },
  workload{ "average/i32_micro", average_i32_micro },
  workload{ "average/i32_micro_widened", average_i32_micro_widened },
  workload{ "average/i32_milli", average_i32_milli },
  workload{ "average/i64_micro", average_i64_micro },
  workload{ "average/float", average_float },
  workload{ "average/shifted_total", average_shifted_total },
  workload{ "integrate/i32_micro_widened", integrate_i32_micro_widened },
  workload{ "integrate/i32_milli", integrate_i32_milli },
  workload{ "integrate/i64_micro", integrate_i64_micro },
  workload{ "integrate/float", integrate_float },
  workload{ "integrate/shifted_total", integrate_shifted_total },
  workload{ "to_milli/i32", to_milli_i32 },
  workload{ "to_milli/i64", to_milli_i64 },
  workload{ "to_float/i32", to_float_i32 },
  workload{ "to_float/i64", to_float_i64 },
  workload{ "to_rpm/i32", to_rpm_i32 },
  workload{ "to_rpm/i64", to_rpm_i64 },
  workload{ "to_rpm/float", to_rpm_float },
  workload{ "calibrate/i32_q16", calibrate_i32_q16 },
  workload{ "calibrate/i32_ppm", calibrate_i32_ppm },
  workload{ "calibrate/i64_q16", calibrate_i64_q16 },
  workload{ "calibrate/float", calibrate_float },
  workload{ "divide/i32", divide_i32 },
  workload{ "divide/i64_small", divide_i64_small },
  workload{ "divide/i64_large", divide_i64_large },
  workload{ "divide/i64_large_by_large", divide_i64_large_by_large },
  workload{ "divide/float", divide_float },
  workload{ "divide/float_by_inverse", multiply_float_by_inverse },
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
    current_ua[k] = static_cast<i32>(next() % 66'000'000U) - 33'000'000;
    voltage_uv[k] = static_cast<i32>(next() % 36'000'000U) + 12'000'000;
    gyro_urad[k] = static_cast<i32>(next() % 70'000'000U) - 35'000'000;
    current_ma[k] = current_ua[k] / 1000;
    voltage_mv[k] = voltage_uv[k] / 1000;
    gyro_mrad[k] = gyro_urad[k] / 1000;
    current_ua64[k] = current_ua[k];
    voltage_uv64[k] = voltage_uv[k];
    gyro_urad64[k] = gyro_urad[k];
    current_a[k] = static_cast<float>(current_ua[k]) * 1e-6f;
    voltage_v[k] = static_cast<float>(voltage_uv[k]) * 1e-6f;
    gyro_rad[k] = static_cast<float>(gyro_urad[k]) * 1e-6f;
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
}  // namespace

int main()
{
  fill_inputs();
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
