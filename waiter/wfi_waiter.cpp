// Checks wfi_waiter's timeouts on a board: the waits must never be short, and
// notifications must not make them longer.
module;
#include <cinttypes>
module arm_mcu_demos;
import std;
import hal;
import hal.util;
import hal.arm_mcu;
import hal.arm_mcu.cortex_m;
using namespace std::chrono_literals;
using hal::u32;
using hal::u64;

namespace {
struct notify_each_time final : hal::timed_callback
{
  void callback() noexcept override
  {
    count = count + 1;
    waiter->notify();
  }
  hal::blocking_waiter* waiter = nullptr;
  u32 volatile count = 0;
};

u32 failures = 0;

u32 microseconds(u64 p_ticks)
{
  return static_cast<u32>(p_ticks / 72U);
}

void check(char const* p_name, bool p_passed, u32 p_us, u32 p_count)
{
  failures += p_passed ? 0U : 1U;
  std::printf("%s %-28s %" PRIu32 " us, %" PRIu32 " notifications\n",
              p_passed ? "PASS" : "FAIL", p_name, p_us, p_count);
}
}  // namespace

void application()
{
  auto clock = resources::clock();
  auto timer = resources::timer();
  auto& waiter = hal::current_waiter();
  static notify_each_time notifier;
  notifier.waiter = &waiter;
  auto const subscription = timer->on_expire(notifier);
  auto now = [&clock]() { return clock->uptime(); };

  std::printf("\n--- waiter test\n");
  waiter.clear();
  u64 start = now();
  bool notified = waiter.block_for(10ms);
  u32 us = microseconds(now() - start);
  check("plain timeout", not notified and us >= 10'000 and us < 10'100, us, 0);

  // Notifications every 1 ms must not extend a 10 ms timeout
  timer->schedule(1ms, hal::timer_mode::periodic);
  waiter.clear();
  notifier.count = 0;
  u32 accepted = 0;
  start = now();
  auto limit = waiter.start_timeout(10ms);
  while (waiter.block_until(limit) and accepted < 100) {
    accepted++;
  }
  us = microseconds(now() - start);
  check("busy timeout", us >= 10'000 and us < 11'100 and accepted < 13, us, accepted);

  // The control: a new block_for() each time never times out
  accepted = 0;
  start = now();
  while (waiter.block_for(10ms) and accepted < 50) {
    accepted++;
  }
  us = microseconds(now() - start);
  check("control: block_for() loop", accepted == 50, us, accepted);
  timer->cancel();

  waiter.clear();
  start = now();
  limit = waiter.start_timeout(10ms);
  hal::sleep_for(3ms);
  notified = waiter.block_until(limit);
  us = microseconds(now() - start);
  check("sleep starts it over", not notified and us >= 13'000 and us < 13'200, us, 0);

  start = now();
  limit = waiter.start_timeout(1ms);
  while (microseconds(now() - start) < 2'000) {
  }
  waiter.notify();
  bool const first = waiter.block_until(limit);
  waiter.notify();
  bool const second = waiter.block_until(limit);
  us = microseconds(now() - start);
  check("one late notification", first and not second and us < 2'100, us, 1);

  // Many short waits, half ended by a notification that lands at a drifting
  // time, so that some land right as the time runs out
  u32 early = 0;
  u32 lost = 0;
  u32 timeouts = 0;
  u32 notifications = 0;
  u32 longest_over = 0;
  start = now();
  for (u32 i = 0; i < 20'000; i++) {
    u32 const limit_us = 100;
    u32 const notify_us = 80 + (i % 40);
    waiter.clear();
    notifier.count = 0;
    auto const began = now();
    limit = waiter.start_timeout(std::chrono::microseconds(limit_us));
    timer->schedule(std::chrono::microseconds(notify_us), hal::timer_mode::one_shot);
    bool const got = waiter.block_until(limit);
    u32 const took = static_cast<u32>(now() - began);
    timer->cancel();
    if (got) {
      notifications++;
      lost += notifier.count == 0 ? 1U : 0U;
    } else {
      timeouts++;
      early += took < (limit_us * 72U) ? 1U : 0U;
    }
    longest_over = std::max(longest_over, took);
  }
  us = microseconds(now() - start);
  check("20,000 races", early == 0 and lost == 0 and timeouts > 0 and longest_over < 72 * 200, us, notifications);
  std::printf("early %" PRIu32 ", false %" PRIu32 ", timeouts %" PRIu32 ", longest wait %" PRIu32 " cycles\n", early, lost, timeouts, longest_over);
  std::printf("%" PRIu32 " failures\ndone\n", failures);
  while (true) {
    hal::sleep_for(1s);
  }
}
