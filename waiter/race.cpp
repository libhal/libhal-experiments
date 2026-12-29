// NOLINTBEGIN
#include <boost/ut.hpp>
import std;
import hal;
import hal.util;
import hal.actuator;

struct bus final : hal::can_transceiver, hal::can_interrupt
{
  hal::can_receive_callback* subscriber = nullptr;
  std::array<hal::can_message, 1> buffer{};
  hal::hertz driver_baud_rate() override { return 1'000'000 * mp_units::si::hertz; }
  // The motor answers every command at once
  void driver_send(hal::can_message const& p_message) override { subscriber->callback(p_message); }
  hal::circular_span<hal::can_message const> driver_receive_buffer() override { return std::span<hal::can_message const>(buffer); }
  hal::usize driver_receive_count() override { return 0; }
  void driver_on_receive(hal::can_receive_callback& p_callback, hal::can_receive_filter) override { subscriber = &p_callback; }
  void driver_clear_receive() noexcept override { subscriber = nullptr; }
};
struct filter final : hal::can_mask_filter { void driver_allow(std::optional<hal::can_mask>) override {} };
struct clock_source final : hal::steady_clock
{
  hal::hertz driver_frequency() override { return 1'000'000 * mp_units::si::hertz; }
  hal::u64 driver_uptime() override { return 0; }
};

int main()
{
  using namespace std::chrono;
  bus can; filter f; clock_source clock; hal::no_op_lock lock;
  hal::actuator::rmd_drc motor(can, can, f, clock, lock, { .id = 1 });
  auto const base = motor.feedback().replies;

  for (auto const gap : { 0us, 1us, 20us, 250us }) {
    std::atomic<bool> stop = false;
    std::atomic<hal::u64> sent = 0;
    std::thread callbacks([&]() {
      // Every byte of reply number N is N, so a mix of two replies shows
      auto next = motor.feedback().replies;
      while (not stop) {
        next++;
        hal::can_message reply{ .id = 0x141, .length = 8 };
        reply.payload.fill(static_cast<hal::byte>(next));
        reply.payload[0] = 0x9C;
        can.subscriber->callback(reply);
        sent++;
        auto const until = steady_clock::now() + gap;
        while (gap != 0us and steady_clock::now() < until) {}
      }
    });
    while (sent < 2) {}
    hal::u64 reads = 0; hal::u64 mixed = 0; hal::u64 torn = 0;
    auto const end = steady_clock::now() + 5s;
    while (steady_clock::now() < end) {
      for (int i = 0; i < 1000; i++) {
        auto const copy = motor.feedback();
        reads++;
        auto const& data = copy.status_2_reply;
        if (std::ranges::adjacent_find(data, std::not_equal_to{}) != data.end()) { torn++; }
        for (auto const byte : copy.status_2_reply) {
          if (byte != static_cast<hal::byte>(copy.replies)) { mixed++; break; }
        }
      }
    }
    stop = true; callbacks.join();
    std::println("reply every {:>5}: {:>11} reads, {:>9} replies, {} wrong copies, {} of them with mixed data bytes", gap, reads, sent.load(), mixed, torn);
  }
  std::println("(first reply number {})", base);
}
// NOLINTEND
