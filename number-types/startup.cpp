// Minimal startup: copy .data, clear .bss, enable the FPU if there is one,
// run main(), then exit through semihosting.
#include <cstdint>

extern "C" {
extern std::uint32_t __bss_start__[], __bss_end__[], __stack_top[];
extern std::uint32_t __data_start__[], __data_end__[], __data_load[];
extern void (*__init_array_start[])(), (*__init_array_end[])();
int main();

std::uint32_t semihost(std::uint32_t p_operation, void const* p_argument)
{
  register std::uint32_t r0 asm("r0") = p_operation;
  register void const* r1 asm("r1") = p_argument;
  asm volatile("bkpt 0xAB" : "+r"(r0) : "r"(r1) : "memory");
  return r0;
}

void test_print(char const* p_text)
{
  constexpr std::uint32_t sys_write0 = 0x04;
  semihost(sys_write0, p_text);
}

[[noreturn]] void quit()
{
  constexpr std::uint32_t sys_exit = 0x18;
  constexpr std::uint32_t application_exit = 0x20026;
  semihost(sys_exit, reinterpret_cast<void const*>(application_exit));
  while (true) {
    asm volatile("wfi");
  }
}

[[noreturn]] void reset_handler()
{
#if defined(__ARM_FP)
  // CPACR: full access to CP10 and CP11
  *reinterpret_cast<std::uint32_t volatile*>(0xE000ED88) |= (0xFU << 20U);
  asm volatile("dsb\n isb");
#endif
  auto const* source = __data_load;
  for (auto* p = __data_start__; p < __data_end__; p++, source++) {
    *p = *source;
  }
  for (auto* p = __bss_start__; p < __bss_end__; p++) {
    *p = 0;
  }
  for (auto* f = __init_array_start; f < __init_array_end; f++) {
    (*f)();
  }
  main();
  quit();
}

[[noreturn]] void fault_handler()
{
  test_print("FAULT\n");
  quit();
}

[[gnu::section(".vectors"), gnu::used]] void const* const vectors[16] = {
  __stack_top,
  reinterpret_cast<void const*>(reset_handler),
  reinterpret_cast<void const*>(fault_handler),
  reinterpret_cast<void const*>(fault_handler),
  reinterpret_cast<void const*>(fault_handler),
  reinterpret_cast<void const*>(fault_handler),
  reinterpret_cast<void const*>(fault_handler),
};
}
