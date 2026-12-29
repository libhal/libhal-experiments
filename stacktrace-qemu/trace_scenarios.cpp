// QEMU harness: each scenario ends in a terminate or fault handler that
// prints a stack trace, then exits QEMU. Pick one with the semihosting
// command line's last number.

module;

#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <span>
#include <string_view>

module arm_mcu_demos;

import hal;
import hal.util;
import hal.arm_mcu.cortex_m;

namespace {
using namespace std::string_view_literals;

void write_hex(hal::uptr p_value)
{
  constexpr std::string_view digits = "0123456789abcdef";
  std::array<char, 10> text{ '0', 'x' };
  for (std::size_t index = 0; index < 8; index++) {
    text[index + 2] = digits[(p_value >> ((7 - index) * 4)) & 0xF];
  }
  hal::write(*resources::console(), std::string_view(text.data(), 10));
}

void print(std::string_view p_text)
{
  hal::write(*resources::console(), p_text);
}

[[noreturn]] void report(std::string_view p_what)
{
  std::array<hal::uptr, 32> buffer{};
  auto const calls = hal::cortex_m::stack_trace(buffer);
  print("TRACE "sv);
  print(p_what);
  print(":"sv);
  for (auto const address : calls) {
    print(" "sv);
    write_hex(address);
  }
  print("\n"sv);
  qemu_exit();
}

void terminate_handler() noexcept
{
  report("terminate"sv);
}

int volatile sink = 0;

// 1: an exception nothing catches, three levels down
[[gnu::noinline]] void throw_level_3()
{
  throw hal::io_error(nullptr);
}
[[gnu::noinline]] void throw_level_2()
{
  throw_level_3();
  sink = sink + 1;
}
[[gnu::noinline]] void throw_level_1()
{
  throw_level_2();
  sink = sink + 1;
}

// 2: a contract violation in a noexcept function, called through a function
// the compiler sees can't throw (so it may get no unwind information)
[[gnu::noinline]] void check_argument(int p_value) noexcept
{
  if (p_value > 2) {
    std::terminate();
  }
  sink = p_value;
}
[[gnu::noinline]] void nounwind_caller(int p_value)
{
  check_argument(p_value);
  sink = sink + 1;
}
[[gnu::noinline]] void contract_level_1(int p_value)
{
  nounwind_caller(p_value);
  sink = sink + 1;
}

// 3 and 5: terminate inside PendSV, interrupting thread code
[[gnu::noinline]] void handler_helper()
{
  std::terminate();
}
void pend_sv_handler()
{
  handler_helper();
  sink = sink + 1;
}
[[gnu::noinline]] void raise_pend_sv()
{
  auto* icsr = reinterpret_cast<std::uint32_t volatile*>(0xE000ED04);
  *icsr = (1U << 28U);
  asm volatile("dsb\n isb" ::: "memory");
  sink = sink + 1;
}
[[gnu::noinline]] void pend_level_1()
{
  raise_pend_sv();
  sink = sink + 1;
}

// 4: a fault in a leaf function, reported by the HardFault handler
void hard_fault_handler()
{
  report("fault"sv);
}
[[gnu::noinline]] void faulting_leaf()
{
  asm volatile("udf #0");
}
[[gnu::noinline]] void fault_level_1()
{
  faulting_leaf();
  sink = sink + 1;
}

// 5: thread code on the process stack
alignas(8) std::array<hal::uptr, 256> process_stack{};
[[gnu::noinline]] void on_process_stack(void (*p_function)())
{
  auto const top = std::bit_cast<hal::uptr>(process_stack.data()) +
                   (process_stack.size() * sizeof(hal::uptr));
  asm volatile(
    "msr psp, %0\n"
    "mrs r0, control\n"
    "orr r0, r0, #2\n"
    "msr control, r0\n"
    "isb\n"
    :
    : "r"(top)
    : "r0", "memory");
  p_function();
  sink = sink + 1;
}

// 6: deeper than the buffer
[[gnu::noinline]] void recurse(int p_depth)
{
  if (p_depth == 0) {
    std::terminate();
  }
  recurse(p_depth - 1);
  sink = sink + 1;
}

// 7: an exception that escapes a noexcept function
[[gnu::noinline]] void escape_level_2() noexcept
{
  throw_level_3();
  sink = sink + 1;
}
[[gnu::noinline]] void escape_level_1()
{
  escape_level_2();
  sink = sink + 1;
}
}  // namespace

void application()
{
  std::set_terminate(terminate_handler);
  hal::cortex_m::initialize_interrupts<16>();
  hal::cortex_m::enable_interrupt(hal::cortex_m::irq::pend_sv,
                                  pend_sv_handler);
  hal::cortex_m::enable_interrupt(hal::cortex_m::irq::hard_fault,
                                  hard_fault_handler);

  switch (qemu_scenario()) {
    case 1:
      throw_level_1();
      break;
    case 2:
      contract_level_1(sink + 3);
      break;
    case 3:
      pend_level_1();
      break;
    case 4:
      fault_level_1();
      break;
    case 5:
      on_process_stack(pend_level_1);
      break;
    case 6:
      recurse(40);
      break;
    case 7:
      escape_level_1();
      break;
    default:
      print("no scenario\n"sv);
      break;
  }
  qemu_exit();
}
