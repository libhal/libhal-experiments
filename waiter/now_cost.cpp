// Measures what a waiter's now(), block_until() and block_for() cost, part by
// part, and what cheaper conversions from cycles to time would cost.
module;
#include <cinttypes>
module arm_mcu_demos;
import std;
import hal;
import hal.util;
import hal.arm_mcu;
import hal.arm_mcu.cortex_m;
using namespace std::chrono_literals;

namespace {
// Candidates for a cheaper cycles -> time conversion.
using hal::i64;
using hal::u16;
using hal::u32;
using hal::u64;

struct quotient
{
  u64 whole;
  u32 rest;
};

// 64-bit by 32-bit division from 32-bit ones (Knuth's algorithm D, as in
// Hacker's Delight's divlu), for CPUs with only a 32-bit divide instruction.
constexpr quotient divide_by_u32(u64 p_num, u32 p_den)
{
  auto const high = static_cast<u32>(p_num >> 32U);
  auto const low = static_cast<u32>(p_num);
  u32 const top = high / p_den;
  u32 rest = high - (top * p_den);
  if (rest == 0) {
    u32 const q = low / p_den;
    return { (static_cast<u64>(top) << 32U) | q, low - (q * p_den) };
  }
  auto const shift = static_cast<u32>(std::countl_zero(p_den));
  u32 const den = p_den << shift;
  u32 const den1 = den >> 16U;
  u32 const den0 = den & 0xFFFFU;
  u64 const scaled = ((static_cast<u64>(rest) << 32U) | low) << shift;
  rest = static_cast<u32>(scaled >> 32U);
  auto const scaled_low = static_cast<u32>(scaled);
  auto digit = [den, den1, den0, &rest](u32 p_next) {
    u32 q = rest / den1;
    u32 r = rest - (q * den1);
    while (q > 0xFFFFU or (q * den0) > ((r << 16U) | p_next)) {
      q--;
      r += den1;
      if (r > 0xFFFFU) {
        break;
      }
    }
    rest = ((rest << 16U) | p_next) - (q * den);
    return q;
  };
  u32 const q1 = digit(scaled_low >> 16U);
  u32 const q0 = digit(scaled_low & 0xFFFFU);
  return { (static_cast<u64>(top) << 32U) | (q1 << 16U) | q0, rest >> shift };
}

// A: the same calculation as hal::duration_from_cycles(), with that division
constexpr i64 time_by_division(u32 p_frequency, u64 p_cycles)
{
  auto const seconds = divide_by_u32(p_cycles, p_frequency);
  auto const rest = divide_by_u32(
    (static_cast<u64>(seconds.rest) * 1'000'000'000U) + (p_frequency - 1U),
    p_frequency);
  return static_cast<i64>((seconds.whole * 1'000'000'000U) + rest.whole);
}

// B: nanoseconds per cycle worked out once, as a whole part and a 64-bit
// fraction, so that a conversion only multiplies.
struct cycle_time
{
  constexpr explicit cycle_time(u32 p_frequency)
  {
    auto const w = divide_by_u32(1'000'000'000U, p_frequency);
    auto const f1 = divide_by_u32(static_cast<u64>(w.rest) << 32U, p_frequency);
    auto const f0 =
      divide_by_u32(static_cast<u64>(f1.rest) << 32U, p_frequency);
    whole = static_cast<u32>(w.whole);
    high = static_cast<u32>(f1.whole);
    low = static_cast<u32>(f0.whole);
    // round the fraction up, so the result is never early
    if (f0.rest != 0) {
      low++;
      if (low == 0) {
        high++;
      }
    }
  }
  // Never less than the exact time, and less than 2 ns more
  constexpr i64 operator()(u64 p_cycles) const
  {
    auto const c1 = static_cast<u32>(p_cycles >> 32U);
    auto const c0 = static_cast<u32>(p_cycles);
    u64 const p00 = static_cast<u64>(c0) * low;
    u64 const p10 = (static_cast<u64>(c1) * low) + (p00 >> 32U);
    u64 const p01 = (static_cast<u64>(c0) * high) + static_cast<u32>(p10);
    u64 const p11 = (static_cast<u64>(c1) * high) + (p10 >> 32U) + (p01 >> 32U);
    return static_cast<i64>((p_cycles * whole) + p11 + 1U);
  }
  u32 whole = 0, high = 0, low = 0;
};

/// A clock that has already been running for some time
struct late_clock final : hal::steady_clock
{
  late_clock(hal::steady_clock& p_clock, u64 p_offset)
    : clock(&p_clock)
    , offset(p_offset)
  {
  }
  hal::hertz driver_frequency() override
  {
    return clock->frequency();
  }
  u64 driver_uptime() override
  {
    return clock->uptime() + offset;
  }
  hal::steady_clock* clock;
  u64 offset;
};

// The same as hal.arm_mcu.cortex_m's, which isn't exported
void sleep_until(auto p_done)
{
  u32 number = 0;
  u32 masked = 0;
  asm volatile("mrs %0, ipsr" : "=r"(number));
  asm volatile("mrs %0, primask" : "=r"(masked));
  if ((number & 0x1FFU) != 0 or (masked & 1U) != 0) [[unlikely]] {
    std::terminate();
  }
  while (true) {
    asm volatile("cpsid i" : : : "memory");
    if (p_done()) {
      asm volatile("cpsie i" : : : "memory");
      return;
    }
    asm volatile("wfi" : : : "memory");
    asm volatile("cpsie i" : : : "memory");
  }
}

struct by_division
{
  explicit by_division(u32)
  {
  }
  i64 operator()(hal::steady_clock& p_clock)
  {
    return time_by_division(
      p_clock.frequency().numerical_value_in(hal::hertz::unit),
      p_clock.uptime());
  }
};
struct by_multiplying
{
  explicit by_multiplying(u32 p_frequency)
    : time(p_frequency)
  {
  }
  i64 operator()(hal::steady_clock& p_clock)
  {
    return time(p_clock.uptime());
  }
  cycle_time time;
};

/// wfi_waiter, but it compares times instead of converting them to cycles and
/// back
template<class Convert>
struct candidate_waiter final : hal::blocking_waiter
{
  candidate_waiter(hal::timed_interrupt& p_timer, hal::steady_clock& p_clock)
    : m_timer(&p_timer)
    , m_clock(&p_clock)
    , m_convert(p_clock.frequency().numerical_value_in(hal::hertz::unit))
    , m_tick(i64(1'000'000'000U /
                 p_clock.frequency().numerical_value_in(hal::hertz::unit)) +
             1)
    , m_subscription(p_timer.on_expire(m_wakeup))
  {
  }
  struct wakeup : hal::timed_callback
  {
    void callback() noexcept override
    {
      expired = true;
    }
    bool volatile expired = false;
  };
  void driver_notify() noexcept override
  {
    m_notified = true;
  }
  void driver_clear() noexcept override
  {
    m_notified = false;
  }
  void driver_block() override
  {
    sleep_until([this]() { return m_notified; });
    m_notified = false;
  }
  time_point driver_now() override
  {
    return time_point(hal::time_duration(m_convert(*m_clock)));
  }
  bool driver_block_until(time_point p_deadline) override
  {
    if (not m_notified and not wait_until(p_deadline, true)) {
      return false;
    }
    m_notified = false;
    return true;
  }
  void driver_sleep_for(hal::time_duration p_duration) override
  {
    auto const start = driver_now();
    std::ignore = wait_until(
      start + std::min(p_duration, time_point::max() - start), false);
  }
  bool wait_until(time_point p_deadline, bool p_notifiable)
  {
    constexpr hal::time_duration longest_step = 1s;
    if (p_deadline <= time_point{}) {
      return false;
    }
    while (true) {
      auto const left = p_deadline - driver_now();
      // The deadline has only passed once the clock is beyond its tick
      auto const step = std::min(left, longest_step) + m_tick;
      if (step <= 0ns) {
        return false;
      }
      m_timer->cancel();
      m_wakeup.expired = false;
      m_timer->schedule(step, hal::timer_mode::one_shot);
      auto const notified = [this, p_notifiable]() {
        return p_notifiable and m_notified;
      };
      sleep_until(
        [this, notified]() { return notified() or m_wakeup.expired; });
      if (notified()) {
        return true;
      }
      if (left <= longest_step) {
        return false;
      }
    }
  }
  hal::timed_interrupt* m_timer;
  hal::steady_clock* m_clock;
  Convert m_convert;
  hal::time_duration m_tick;
  wakeup m_wakeup{};
  bool volatile m_notified = false;
  hal::subscription m_subscription;
};

u32 cycle_count()
{
  return *reinterpret_cast<u32 volatile*>(0xE000'1004);
}
u64 volatile sink = 0;

// The shortest of 50 runs, less the cost of reading the counter
template<class F>
[[gnu::noinline]] u32 cost(F p_run)
{
  u32 best = ~0U;
  u32 empty = ~0U;
  for (int i = 0; i < 50; i++) {
    u32 start = cycle_count();
    empty = std::min(empty, cycle_count() - start);
    start = cycle_count();
    p_run();
    best = std::min(best, cycle_count() - start);
  }
  return best - empty;
}

[[gnu::noinline]] u64 nothing(u32, u64 c)
{
  return c;
}
[[gnu::noinline]] u64 now_util(u32 f, u64 c)
{
  return hal::duration_from_cycles(f * mp_units::si::unit_symbols::Hz, c)
    .count();
}
[[gnu::noinline]] u64 now_division(u32 f, u64 c)
{
  return time_by_division(f, c);
}
[[gnu::noinline]] u64 now_multiply(cycle_time const& t, u64 c)
{
  return t(c);
}
[[gnu::noinline]] u64 native_divide(u32 f, u64 c)
{
  return c / f;
}
[[gnu::noinline]] u64 fast_divide(u32 f, u64 c)
{
  return divide_by_u32(c, f).whole;
}
[[gnu::noinline]] u64 cycles_util(u32 f, u64 ns)
{
  return hal::cycles_per(f * mp_units::si::unit_symbols::Hz,
                         hal::time_duration(static_cast<i64>(ns)));
}
[[gnu::noinline]] cycle_time make_cycle_time(u32 f)
{
  return cycle_time(f);
}

struct row
{
  u32 now, latched, passed, one_us, over_100us;
};

[[gnu::noinline]] row measure(hal::blocking_waiter& w)
{
  row r{};
  static hal::blocking_waiter::time_point volatile* unused = nullptr;
  std::ignore = unused;
  hal::blocking_waiter::time_point deadline;
  r.now = cost([&]() { deadline = w.now() + 10ms; });
  sink = static_cast<u64>(deadline.time_since_epoch().count());
  r.latched = cost([&]() {
    w.notify();
    std::ignore = w.block_until(deadline);
  });
  auto const old = w.now() - 1us;
  w.clear();
  r.passed = cost([&]() { std::ignore = w.block_until(old); });
  r.one_us = cost([&]() { std::ignore = w.block_for(1us); });
  r.over_100us = cost([&]() { std::ignore = w.block_for(100us); }) - 7200U;
  return r;
}

void print(char const* p_name, row const& r)
{
  std::printf("%-22s %6" PRIu32 " %8" PRIu32 " %7" PRIu32 " %9" PRIu32
              " %11" PRIu32 "\n",
              p_name,
              r.now,
              r.latched,
              r.passed,
              r.one_us,
              r.over_100us);
}
}  // namespace

void application()
{
  auto clock = resources::clock();
  auto timer = resources::timer();
  auto& c = *clock;
  u32 volatile frequency_source = 72'000'000U;
  u32 const f = frequency_source;
  cycle_time const time(f);

  std::printf("\n--- parts, in cycles at 72 MHz\n");
  std::printf("frequency() %" PRIu32 "\n", cost([&]() {
                sink = c.frequency().numerical_value_in(hal::hertz::unit);
              }));
  std::printf("uptime() %" PRIu32 "\n", cost([&]() { sink = c.uptime(); }));
  std::printf("work out the multiplier %" PRIu32 "\n",
              cost([&]() { sink = make_cycle_time(f).low; }));
  std::printf("%-10s %7s %7s | %7s %8s %8s | %9s\n",
              "uptime",
              "u64/u32",
              "fast",
              "util",
              "division",
              "multiply",
              "cycles_per");
  struct
  {
    char const* name;
    u64 seconds;
  } const times[] = { { "10 s", 10 },
                      { "2 min", 120 },
                      { "1 day", 86'400 },
                      { "1 year", 31'536'000 } };
  for (auto const& t : times) {
    u64 const cycles = (t.seconds * f) + 12'345'678U;
    u64 const ns = now_util(f, cycles);
    u32 const call = cost([&]() { sink = nothing(f, cycles); });
    u32 const a = cost([&]() { sink = native_divide(f, cycles); }) - call;
    u32 const b = cost([&]() { sink = fast_divide(f, cycles); }) - call;
    u32 const u = cost([&]() { sink = now_util(f, cycles); }) - call;
    u32 const d = cost([&]() { sink = now_division(f, cycles); }) - call;
    u32 const m = cost([&]() { sink = now_multiply(time, cycles); }) - call;
    u32 const p = cost([&]() { sink = cycles_util(f, ns); }) - call;
    std::printf(
      "%-10s %7" PRIu32 " %7" PRIu32 " | %7" PRIu32 " %8" PRIu32 " %8" PRIu32
      " | %9" PRIu32 "%s\n",
      t.name,
      a,
      b,
      u,
      d,
      m,
      p,
      (now_division(f, cycles) == ns and now_multiply(time, cycles) - ns < 2)
        ? ""
        : " WRONG");
  }

  std::printf("%-22s %6s %8s %7s %9s %11s\n",
              "waiter",
              "now()",
              "latched",
              "passed",
              "1us wait",
              "100us extra");
  print("current, SysTick", measure(hal::current_waiter()));
  for (auto const& t : times) {
    late_clock late(c, t.seconds * f);
    std::printf("after %s, TIM2\n", t.name);
    {
      hal::cortex_m::wfi_waiter w(timer, late);
      print("  current", measure(w));
    }
    {
      candidate_waiter<by_division> w(*timer, late);
      print("  faster division", measure(w));
    }
    {
      candidate_waiter<by_multiplying> w(*timer, late);
      print("  multiply", measure(w));
    }
  }
  // What starting a timer costs, and the conversion in it
  for (auto const wait : { 1us, 100us, 10'000us }) {
    u64 const ns = static_cast<u64>(hal::time_duration(wait).count());
    u32 const call = cost([&]() { sink = nothing(f, ns); });
    u32 const start_cost =
      cost([&]() { timer->schedule(wait, hal::timer_mode::one_shot); });
    u32 const cancel_cost = cost([&]() { timer->cancel(); });
    std::printf("%5d us: TIM2 schedule() %" PRIu32 ", cancel() %" PRIu32
                ", cycles_per() %" PRIu32 "\n",
                static_cast<int>(wait.count()),
                start_cost,
                cancel_cost,
                cost([&]() { sink = cycles_util(f, ns); }) - call);
  }
  {
    // A wait must never end early
    late_clock late(c, 31'536'000ULL * f);
    candidate_waiter<by_multiplying> w(*timer, late);
    u32 early = 0;
    u32 notified = 0;
    u32 most = 0;
    for (u32 i = 0; i < 20'000; i++) {
      u32 const ns = 1 + ((i * 7'919U) % 200'000U);
      u32 const start = cycle_count();
      notified +=
        w.block_until(w.now() + std::chrono::nanoseconds(ns)) ? 1U : 0U;
      u32 const took = cycle_count() - start;
      u32 const wanted = static_cast<u32>(((u64(ns) * 72U) + 999U) / 1'000U);
      early += took < wanted ? 1U : 0U;
      if (took >= wanted) {
        most = std::max(most, took - wanted);
      }
    }
    std::printf("20,000 waits: %" PRIu32 " early, %" PRIu32
                " notified, at most %" PRIu32 " cycles late\n",
                early,
                notified,
                most);
  }
  std::printf("done\n");
  while (true) {
    hal::sleep_for(1s);
  }
}
