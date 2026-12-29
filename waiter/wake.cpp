// NOLINTBEGIN
#include <boost/ut.hpp>
import std;
import hal;
using namespace std::chrono_literals;
struct host_waiter final : hal::blocking_waiter
{
  std::mutex m; std::condition_variable c; bool n = false;
  void driver_notify() noexcept override { { std::scoped_lock h(m); n = true; } c.notify_one(); }
  void driver_block() override { std::unique_lock h(m); c.wait(h, [&] { return n; }); n = false; }
  bool driver_block_for(hal::time_duration t) override { std::unique_lock h(m); bool r = c.wait_for(h, t, [&] { return n; }); n = false; return r; }
  void driver_sleep_for(hal::time_duration t) override { std::this_thread::sleep_for(t); }
  void driver_clear() noexcept override { std::scoped_lock h(m); n = false; }
};
host_waiter w;
hal::blocking_waiter& get() { return w; }
hal::notifier notifier;
alignas(128) hal::u32 volatile done = 0;
alignas(128) std::atomic<hal::u32> go = 0;
int main()
{
  hal::set_waiter_provider(get);
  std::atomic<bool> stop = false;
  std::thread completer([&]() {
    hal::u32 seen = 0;
    while (not stop) {
      auto const now = go.load(std::memory_order_acquire);
      if (now == seen) { continue; }
      seen = now;
      for (hal::u32 volatile i = 0; i < (now % 64); i = i + 1) {}
      done = now;
      notifier.notify();
    }
  });
  int missed = 0; hal::u32 i = 0;
  auto const end = std::chrono::steady_clock::now() + 20s;
  while (std::chrono::steady_clock::now() < end) {
    i++;
    go.store(i, std::memory_order_release);
    for (hal::u32 volatile k = 0; k < ((i / 64) % 64); k = k + 1) {}
    hal::notifier::scope operation(notifier, hal::notifier::no_disarm{});
    while (done != i) {
      if (not operation.block_for(20ms)) { missed++; }
    }
  }
  stop = true; completer.join();
  std::println("{} operations, {} missed wake-ups", i, missed);
}
// NOLINTEND
