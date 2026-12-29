#include <cstdint>
extern "C" {
extern std::uint32_t __bss_start__[], __bss_end__[], __stack_top[];
extern std::uint32_t __data_start__[], __data_end__[], __data_load[];
extern void (*__init_array_start[])(), (*__init_array_end[])();
int main();
[[noreturn]] void quit();
void print_fault();
[[noreturn]] void reset_handler()
{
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
void fault_handler()
{
  print_fault();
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
void _init() {}
void _fini() {}
}
