// Scratch benchmark for the user's question on libhal/libhal-util#148/#149:
// how fast is a GPIO access by register, by direct driver call and by virtual
// call, and how does that compare with the bit-bang drivers' cost per bit.
// Prints its results on USART1. Not part of the repo.
module arm_mcu_demos;

import std;

import hal;
import hal.util;
import hal.arm_mcu.stm32f1;

namespace {
constexpr hal::u32 iterations = 1000;
constexpr hal::u32 ops_per_iteration = 8;

// GPIOA (RM0008 section 3.3) and DWT CYCCNT
constexpr std::uintptr_t gpioa_idr = 0x4001'0808;
constexpr std::uintptr_t gpioa_bsrr = 0x4001'0810;
constexpr std::uintptr_t dwt_cyccnt = 0xE000'1004;

auto* const idr = reinterpret_cast<hal::u32 volatile*>(gpioa_idr);
auto* const bsrr = reinterpret_cast<hal::u32 volatile*>(gpioa_bsrr);
auto* const cyccnt = reinterpret_cast<hal::u32 volatile*>(dwt_cyccnt);

hal::u32 volatile sink = 0;
hal::u32 sink_hz = 72'000'000;

inline void barrier()
{
  asm volatile("" ::: "memory");
}

// Hides where a reference came from, so the compiler can't devirtualize
// calls through it.
template<class T>
T& opaque(T& p_object)
{
  T* pointer = &p_object;
  asm volatile("" : "+r"(pointer));
  return *pointer;
}

// Cycles for `iterations` loops of 8 calls of p_operation
template<class Operation>
[[gnu::noinline]] hal::u32 run(Operation p_operation)
{
  hal::u32 const start = *cyccnt;
  for (hal::u32 i = 0; i < iterations; i++) {
    p_operation(true);
    barrier();
    p_operation(false);
    barrier();
    p_operation(true);
    barrier();
    p_operation(false);
    barrier();
    p_operation(true);
    barrier();
    p_operation(false);
    barrier();
    p_operation(true);
    barrier();
    p_operation(false);
    barrier();
  }
  return *cyccnt - start;
}

void print(std::string_view p_text)
{
  hal::write(*resources::console(), p_text);
}

// A copy of hal::stm32f1::output_pin::driver_level(bool): the port and pin
// come from memory, like the driver's members.
struct pin_copy
{
  hal::u8 port;
  hal::u8 pin;
};
pin_copy volatile copied_pin{ .port = 'A', .pin = 5 };

inline void copy_level(bool p_high)
{
  constexpr std::uintptr_t port_a_bsrr = 0x4001'0810;
  constexpr std::uintptr_t port_spacing = 0x400;
  hal::u8 const port = copied_pin.port;
  hal::u8 const pin = copied_pin.pin;
  auto* const reg = reinterpret_cast<hal::u32 volatile*>(
    port_a_bsrr + (static_cast<std::uintptr_t>(port - 'A') * port_spacing));
  *reg = (p_high ? 1U : (1U << 16U)) << pin;
}

[[gnu::noinline]] void copy_level_call(bool p_high)
{
  copy_level(p_high);
}

// Busy-waits, so a debugger can still reach the core (no WFI)
void spin_for_microseconds(hal::u32 p_microseconds)
{
  hal::u32 const start = *cyccnt;
  hal::u32 const hz = sink_hz;
  hal::u32 const ticks = (hz / 1'000'000U) * p_microseconds;
  while ((*cyccnt - start) < ticks) {
    barrier();
  }
}

// Prints p_cycles / p_count with two decimals
void print_result(std::string_view p_name, hal::u64 p_cycles, hal::u64 p_count)
{
  hal::u64 const hundredths = ((p_cycles * 100) + (p_count / 2)) / p_count;
  std::array<char, 96> line{};
  auto* end = std::ranges::copy(p_name, line.data()).out;
  *end++ = ',';
  end = std::to_chars(end, line.data() + line.size(), hundredths / 100).ptr;
  *end++ = '.';
  if ((hundredths % 100) < 10) {
    *end++ = '0';
  }
  end = std::to_chars(end, line.data() + line.size(), hundredths % 100).ptr;
  *end++ = '\n';
  print({ line.data(), end });
}
}  // namespace

void application()
{
  using namespace std::chrono_literals;
  using namespace mp_units::si::unit_symbols;

  auto clock = resources::clock();  // enables DWT CYCCNT

  hal::stm32f1::output_pin sck({ .port = 'A', .pin = 5 });   // SPI_SCK1
  hal::stm32f1::output_pin copi({ .port = 'A', .pin = 7 });  // SPI_SDO1
  hal::stm32f1::input_pin cipo({ .port = 'A', .pin = 6 });   // SPI_SDI1
  hal::stm32f1::output_pin scl({ .port = 'B', .pin = 6 });   // I2C_SCL
  hal::stm32f1::output_pin sda({ .port = 'B', .pin = 7 });   // I2C_SDA
  hal::stm32f1::output_pin chip_select({ .port = 'A', .pin = 4 });
  chip_select.level(true);

  hal::output_pin& virtual_sck = opaque<hal::output_pin>(sck);
  hal::input_pin& virtual_cipo = opaque<hal::input_pin>(cipo);
  hal::steady_clock& virtual_clock = opaque<hal::steady_clock>(*clock);

  sink_hz = static_cast<hal::u32>(
    clock->frequency().numerical_value_in(hal::hertz::unit));
  constexpr hal::u32 sck_mask = 1U << 5U;
  constexpr hal::u64 ops = hal::u64{ iterations } * ops_per_iteration;

  while (true) {
    print("--- start, cpu hz=");
    {
      std::array<char, 16> text{};
      auto const hz = clock->frequency().numerical_value_in(hal::hertz::unit);
      auto* end = std::to_chars(text.data(), text.data() + text.size(), hz).ptr;
      print({ text.data(), end });
      print("\n");
    }

    hal::u32 const empty = run([](bool) {});
    print_result("empty loop (per op)", empty, ops);

    auto net = [&](hal::u32 p_cycles) -> hal::u64 {
      return p_cycles > empty ? p_cycles - empty : 0;
    };

    print_result("register BSRR write",
                 net(run([](bool p_level) {
                   *bsrr = p_level ? sck_mask : (sck_mask << 16U);
                 })),
                 ops);
    print_result("register IDR read", net(run([](bool) {
                   sink = (*idr >> 5U) & 1U;
                 })),
                 ops);
    print_result("register CYCCNT read", net(run([](bool) {
                   sink = *cyccnt;
                 })),
                 ops);
    print_result("copy of driver_level inlined",
                 net(run([](bool p_level) { copy_level(p_level); })),
                 ops);
    print_result("copy of driver_level direct call",
                 net(run([](bool p_level) { copy_level_call(p_level); })),
                 ops);
    print_result("output_pin level(bool) virtual",
                 net(run([&](bool p_level) { virtual_sck.level(p_level); })),
                 ops);
    print_result("output_pin level() virtual", net(run([&](bool) {
                   sink = virtual_sck.level() ? 1U : 0U;
                 })),
                 ops);
    print_result("input_pin level() virtual", net(run([&](bool) {
                   sink = virtual_cipo.level() ? 1U : 0U;
                 })),
                 ops);
    print_result("steady_clock uptime() virtual", net(run([&](bool) {
                   sink = static_cast<hal::u32>(virtual_clock.uptime());
                 })),
                 ops);

    // bit-bang spi as fast as the pin calls allow: one tick per half period
    {
      std::array<hal::byte, 32> out{};
      std::array<hal::byte, 32> in{};
      for (std::size_t i = 0; i < out.size(); i++) {
        out[i] = static_cast<hal::byte>((i * 37U) + 0xA5U);
      }
      for (auto const mode : { hal::spi_mode::m0, hal::spi_mode::m3 }) {
        hal::bit_bang_spi spi(
          sck, copi, cipo, clock, { .clock_rate = 36 * MHz, .bus_mode = mode });
        chip_select.level(false);
        hal::u32 const start = *cyccnt;
        spi.transfer({ out }, { in });
        hal::u32 const cycles = *cyccnt - start;
        chip_select.level(true);
        print_result(mode == hal::spi_mode::m0 ? "bit_bang_spi max m0 (per bit)"
                                               : "bit_bang_spi max m3 (per bit)",
                     cycles,
                     out.size() * 8U);
      }
    }

    // bit-bang i2c as fast as the pin calls allow, for the logic analyzer.
    // Nothing answers 0x55, so each write is START, 0x55, NACK, STOP.
    {
      hal::bit_bang_i2c i2c(scl, sda, clock, { .clock_rate = 10 * MHz });
      std::array<hal::byte, 1> const data{ 0xA5 };
      for (int i = 0; i < 20; i++) {
        try {
          hal::write(i2c, 0x55, { data });
        } catch (hal::no_such_device const&) {
        }
        spin_for_microseconds(200);
      }
    }
    print("--- end\n");
    spin_for_microseconds(500'000);
  }
}
