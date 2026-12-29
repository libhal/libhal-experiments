// Throw-to-catch latency benchmark for libexcept.
//
// Each scenario throws from depth 1 or 9 and catches in main(). mark_start()
// runs right before the throw and mark_stop() first thing in the catch block.
//
// Hardware build: the markers read DWT->CYCCNT, and results land in
// `results`, which the debugger reads after `results.done` is set.
// QEMU build (-DQEMU): the markers do nothing; an instruction-counting plugin
// counts what runs between their first instructions. Exits over semihosting.
#include <cstdint>

#ifndef REPS
#define REPS 32
#endif

namespace {
constexpr int scenario_count = 4;

struct scenario_result
{
  std::uint32_t first;
  std::uint32_t min;
  std::uint32_t max;
  std::uint32_t sum;
};
}  // namespace

extern "C" {
struct
{
  std::uint32_t magic;  // 0xbe9c0001 once the run is done
  std::uint32_t fault;
  std::uint32_t reps;
  std::uint32_t core_clock;
  scenario_result scenario[scenario_count];
} volatile results;
}

#ifdef QEMU
extern "C" int semihost(int p_op, void const* p_arg)
{
  register int r0 asm("r0") = p_op;
  register void const* r1 asm("r1") = p_arg;
  asm volatile("bkpt 0xab" : "+r"(r0) : "r"(r1) : "memory");
  return r0;
}
extern "C" [[noreturn]] void quit()
{
  semihost(0x18, reinterpret_cast<void const*>(0x20026));
  while (true) {
  }
}
#else
extern "C" [[noreturn]] void quit()
{
  while (true) {
  }
}
#endif

namespace {
auto& dwt_cyccnt = *reinterpret_cast<std::uint32_t volatile*>(0xE000'1004);
auto& dwt_ctrl = *reinterpret_cast<std::uint32_t volatile*>(0xE000'1000);
auto& demcr = *reinterpret_cast<std::uint32_t volatile*>(0xE000'EDFC);

std::uint32_t volatile start_count = 0;
std::uint32_t volatile last_count = 0;
int volatile sink = 0;
}  // namespace

extern "C" [[gnu::noinline]] void mark_start()
{
#ifndef QEMU
  start_count = dwt_cyccnt;
#else
  asm volatile("" ::: "memory");
#endif
}

extern "C" [[gnu::noinline]] void mark_stop()
{
#ifndef QEMU
  last_count = dwt_cyccnt - start_count;
#else
  asm volatile("" ::: "memory");
#endif
}

struct guard
{
  ~guard() { sink = sink + 1; }
};

// No cleanup: a short compact-model entry, inlined in the index table.
[[gnu::noinline]] int plain(int p_depth)
{
  if (p_depth == 0) {
    mark_start();
    throw 1;
  }
  int const result = plain(p_depth - 1);
  sink = sink + result;
  return result + 1;
}

// A destructor: a generic-model entry with an LSDA and a landing pad, so the
// runtime enters every frame, runs the cleanup and resumes.
[[gnu::noinline]] void cleanup(int p_depth)
{
  guard g;
  if (p_depth == 0) {
    mark_start();
    throw 1;
  }
  cleanup(p_depth - 1);
}

namespace {
void (*const bodies[scenario_count])() = {
  [] { plain(0); },
  [] { plain(8); },
  [] { cleanup(0); },
  [] { cleanup(8); },
};

void enable_cycle_counter()
{
#ifndef QEMU
  demcr = demcr | (1U << 24);  // TRCENA
  dwt_cyccnt = 0;
  dwt_ctrl = dwt_ctrl | 1U;  // CYCCNTENA
#endif
}

// STM32F103: HSI / 2 x 16 = 64 MHz, 2 flash wait states, prefetch on, APB1
// at 32 MHz. Without CLOCK64 the core stays on the 8 MHz HSI, 0 wait states.
std::uint32_t configure_clock()
{
#if defined(CLOCK64) and not defined(QEMU)
  auto& flash_acr = *reinterpret_cast<std::uint32_t volatile*>(0x4002'2000);
  auto& rcc_cr = *reinterpret_cast<std::uint32_t volatile*>(0x4002'1000);
  auto& rcc_cfgr = *reinterpret_cast<std::uint32_t volatile*>(0x4002'1004);
  flash_acr = (1U << 4) | 0b010U;
  rcc_cfgr = (0b1110U << 18) | (0b100U << 8);
  rcc_cr = rcc_cr | (1U << 24);
  while ((rcc_cr & (1U << 25)) == 0) {
  }
  rcc_cfgr = (rcc_cfgr & ~0b11U) | 0b10U;
  while ((rcc_cfgr & 0b1100U) != 0b1000U) {
  }
  return 64'000'000;
#else
  return 8'000'000;
#endif
}
}  // namespace

int main()
{
  results.core_clock = configure_clock();
  enable_cycle_counter();
  results.reps = REPS;

  for (int s = 0; s < scenario_count; s++) {
    std::uint32_t min = UINT32_MAX;
    std::uint32_t max = 0;
    std::uint32_t sum = 0;
    std::uint32_t first = 0;
    for (int rep = 0; rep < REPS; rep++) {
      try {
        bodies[s]();
      } catch (int) {
        mark_stop();
      }
      auto const count = last_count;
      if (rep == 0) {
        first = count;
      }
      min = (count < min) ? count : min;
      max = (count > max) ? count : max;
      sum = sum + count;
    }
    results.scenario[s].first = first;
    results.scenario[s].min = min;
    results.scenario[s].max = max;
    results.scenario[s].sum = sum;
  }
  results.magic = 0xbe9c'0001;
  quit();
}

extern "C" void print_fault()
{
  results.fault = 1;
  quit();
}
