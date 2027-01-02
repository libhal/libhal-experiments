module;

#include <cinttypes>
#include <cstdio>

module arm_mcu_demos;

import std;

import hal;
import hal.util;

using namespace std::chrono_literals;

// Reads commands from the console with a hal::serial_range. serial_range.py
// sends them and checks the answers.
namespace {
int milliseconds(hal::time_duration p_time)
{
  return static_cast<int>(p_time / 1ms);
}

/// A "+IPD,<length>:<json>" message, read like the example in the docs
void read_command(hal::serial_range& p_received)
{
  std::array<char, 8> header{};
  auto const start = hal::read_until(p_received, "+IPD,", header);
  auto const length = hal::read_integer<int>(p_received).value_or(0);
  auto json = p_received | std::views::drop(1) | std::views::take(length);
  int speed = 0;
  int turn = 0;
  for (auto field : json | std::views::lazy_split(',')) {
    std::array<char, 16> buffer{};
    auto const name = hal::read_until(field, ":", buffer).value_or("");
    if (name.contains(R"("speed")")) {
      speed = hal::read_integer<int>(field).value_or(0);
    } else if (name.contains(R"("turn")")) {
      turn = hal::read_integer<int>(field).value_or(0);
    }
  }
  std::printf("json %d %d %d\n", start.has_value(), speed, turn);
}

/// "<count>:" and that many bytes, answered with a checksum
void read_bulk(hal::serial_range& p_received)
{
  auto const count = hal::read_integer<int>(p_received).value_or(0);
  hal::u32 checksum = 0;
  for (char const letter :
       p_received | std::views::drop(1) | std::views::take(count)) {
    checksum = (checksum * 31U) + static_cast<unsigned char>(letter);
  }
  std::printf("bulk %d %" PRIu32 "\n", count, checksum);
}

/// Run one command. Returns false for 'x', which switches the way of waiting.
bool run(hal::serial_range& p_received)
{
  auto& clock = hal::current_waiter();
  auto next = p_received.begin();
  char command = '?';
  try {
    command = *next;
  } catch (hal::timed_out const&) {
    return true;  // Nothing was sent
  }
  ++next;

  auto const begin = clock.now();
  try {
    switch (command) {
      case 'j':
        read_command(p_received);
        break;
      case 'b':
        read_bulk(p_received);
        break;
      case 't':  // A byte that never arrives
        std::printf("unexpected %d\n", static_cast<int>(*next));
        break;
      case 'o': {  // Fall behind by more than the receive buffer
        hal::sleep_for(200ms);
        auto const first = *next;
        std::printf("unexpected %d\n", static_cast<int>(first));
        break;
      }
      case 'x':
        return false;
      default:
        std::printf("unknown command %d\n", static_cast<int>(command));
        break;
    }
  } catch (hal::timed_out const&) {
    std::printf("timeout %d\n", milliseconds(clock.now() - begin));
  } catch (hal::no_buffer_space const&) {
    std::printf("lost\n");
  }
  return true;
}
}  // namespace

void application()
{
  auto console = resources::console();
  auto interrupt = resources::console_interrupt();

  while (true) {
    {
      hal::serial_range received(console, 500ms);
      std::printf("ready polling\n");
      while (run(received)) {
      }
    }
    {
      hal::serial_range received(console, interrupt, 500ms);
      std::printf("ready interrupt\n");
      while (run(received)) {
      }
    }
  }
}
