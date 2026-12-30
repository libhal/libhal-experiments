// Checks wfi_waiter's deadlines on a board: the waits must never be short, and
// neither notifications nor other waits may make them longer.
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
  // Turn off the bits that keep clocks running in low-power modes for a
  // debugger, which only a power cycle resets. Without them, the cycle counter
  // has to keep counting during sleep on its own.
  auto* const debug_control = reinterpret_cast<u32 volatile*>(0xE004'2004);
  auto* const debug_status = reinterpret_cast<u32 volatile*>(0xE000'EDF0);
  u32 const debug_before = *debug_control;
  *debug_control = debug_before & ~0b111U;

  auto clock = resources::clock();
  auto timer = resources::timer();
  auto timer_clock = resources::wide_timer_clock();
  auto& waiter = hal::current_waiter();
  static notify_each_time notifier;
  notifier.waiter = &waiter;
  auto const subscription = timer->on_expire(notifier);
  auto now = [&clock]() { return clock->uptime(); };

  std::printf("\n--- waiter test\n");
  std::printf("DBGMCU_CR was 0x%" PRIx32 ", is 0x%" PRIx32
              ", debugger connected: %" PRIu32 "\n",
              debug_before, *debug_control, *debug_status & 1U);

  // The cycle counter against a hardware timer, while the CPU sleeps
  u64 const hardware_start = timer_clock->uptime();
  u64 start = now();
  hal::sleep_for(2s);
  u32 us = microseconds(now() - start);
  auto const hardware_us = static_cast<u32>(
    hal::duration_from_cycles(timer_clock->frequency(),
                              timer_clock->uptime() - hardware_start) /
    1us);
  u32 const apart = us > hardware_us ? us - hardware_us : hardware_us - us;
  std::printf("2 s asleep: cycle counter %" PRIu32 " us, timer %" PRIu32
              " us\n", us, hardware_us);
  check("cycle counter in sleep", apart < 50 and us >= 2'000'000, us, 0);

  waiter.clear();
  start = now();
  bool notified = waiter.block_for(10ms);
  us = microseconds(now() - start);
  check("plain timeout", not notified and us >= 10'000 and us < 10'100, us, 0);

  // Notifications every 1 ms must not move a deadline
  timer->schedule(1ms, hal::timer_mode::periodic);
  waiter.clear();
  u32 accepted = 0;
  start = now();
  auto deadline = waiter.now() + 10ms;
  while (waiter.block_until(deadline) and accepted < 100) {
    accepted++;
  }
  us = microseconds(now() - start);
  check("notified every 1 ms", us >= 10'000 and us < 10'100 and accepted < 13, us, accepted);

  // As often as the timer can: the loop must still end
  timer->schedule(20us, hal::timer_mode::periodic);
  waiter.clear();
  accepted = 0;
  start = now();
  deadline = waiter.now() + 10ms;
  while (waiter.block_until(deadline) and accepted < 5'000) {
    accepted++;
  }
  us = microseconds(now() - start);
  check("notified every 20 us", us >= 10'000 and us < 10'200, us, accepted);
  timer->cancel();

  waiter.clear();
  start = now();
  deadline = waiter.now() + 10ms;
  hal::sleep_for(3ms);
  notified = waiter.block_for(2ms) or waiter.block_until(deadline);
  us = microseconds(now() - start);
  check("other waits count toward it", not notified and us >= 10'000 and us < 10'100, us, 0);

  start = now();
  deadline = waiter.now() + 1ms;
  while (microseconds(now() - start) < 2'000) {
  }
  waiter.notify();
  bool const first = waiter.block_until(deadline);
  bool const second = waiter.block_until(deadline);
  us = microseconds(now() - start);
  check("latched after the deadline", first and not second and us < 2'100, us, 1);

  start = now();
  notified = waiter.block_for(2'500ms);
  us = microseconds(now() - start);
  check("longer than one step", not notified and us >= 2'500'000 and us < 2'500'200, us, 0);

  // Many short waits, half ended by a notification that lands at a drifting
  // time, so that some land right at the deadline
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
    deadline = waiter.now() + std::chrono::microseconds(limit_us);
    timer->schedule(std::chrono::microseconds(notify_us), hal::timer_mode::one_shot);
    bool const got = waiter.block_until(deadline);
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

  // Costs, each from the shortest of 100 runs
  u32 empty = ~0U;
  u32 read = ~0U;
  u32 latched = ~0U;
  u32 shortest = ~0U;
  for (u32 i = 0; i < 100; i++) {
    u64 t = now();
    empty = std::min(empty, static_cast<u32>(now() - t));
    t = now();
    deadline = waiter.now() + 10ms;
    read = std::min(read, static_cast<u32>(now() - t));
    waiter.notify();
    t = now();
    std::ignore = waiter.block_until(deadline);
    latched = std::min(latched, static_cast<u32>(now() - t));
    t = now();
    std::ignore = waiter.block_for(1us);
    shortest = std::min(shortest, static_cast<u32>(now() - t));
  }
  std::printf("cycles: now() + 10ms %" PRIu32 ", block_until() with a latched notification %" PRIu32 ", block_for(1us) %" PRIu32 "\n",
              read - empty, latched - empty, shortest - empty);
  std::printf("%" PRIu32 " failures\ndone\n", failures);
  while (true) {
    hal::sleep_for(1s);
  }
}
