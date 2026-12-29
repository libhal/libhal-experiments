// QEMU harness platform: a console over Arm semihosting, nothing else.
// Runs on `qemu-system-arm -M netduino2` (Cortex-M3, flash at 0x08000000,
// RAM at 0x20000000), which fits images linked for the stm32f103c8.

module;

#include <array>
#include <span>

module arm_mcu_demos;

import hal;

namespace {
int semihost(int p_operation, void const* p_argument)
{
  register int r0 asm("r0") = p_operation;
  register void const* r1 asm("r1") = p_argument;
  asm volatile("bkpt 0xAB" : "+r"(r0) : "r"(r1) : "memory");
  return r0;
}

class semihost_console final : public hal::serial
{
private:
  void driver_configure(settings const&) override
  {
  }

  void driver_write(mem::scatter_span<hal::byte const> p_data) override
  {
    for (auto const byte : p_data) {
      char const character = static_cast<char>(byte);
      semihost(0x03, &character);  // SYS_WRITEC
    }
  }

  hal::circular_span<hal::byte const> driver_receive_buffer() override
  {
    return std::span<hal::byte const>(m_buffer);
  }

  hal::usize driver_receive_cursor() override
  {
    return 0;
  }

  std::array<hal::byte, 1> m_buffer{};
};
}  // namespace

namespace resources {
hal::static_ref<hal::serial> console()
{
  static semihost_console console;
  return console;
}
}  // namespace resources

void initialize_platform()
{
}

void qemu_exit()
{
  register int r0 asm("r0") = 0x18;        // SYS_EXIT
  register int r1 asm("r1") = 0x20026;     // ADP_Stopped_ApplicationExit
  asm volatile("bkpt 0xAB" : : "r"(r0), "r"(r1) : "memory");
  while (true) {
  }
}

int qemu_scenario()
{
  static std::array<char, 64> text{};
  struct
  {
    char* buffer;
    int length;
  } block{ text.data(), static_cast<int>(text.size()) };
  if (semihost(0x15, &block) != 0) {  // SYS_GET_CMDLINE
    return 0;
  }
  int value = 0;
  for (int i = 0; i < block.length; i++) {
    if (text[i] >= '0' and text[i] <= '9') {
      value = (value * 10) + (text[i] - '0');
    } else {
      value = 0;
    }
  }
  return value;
}
