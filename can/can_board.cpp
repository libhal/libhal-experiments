import std;
import hal;
import hal.util;
import hal.micromod;

using namespace std::chrono_literals;
namespace mm = hal::micromod;

namespace {
hal::serial* out = nullptr;
int failures = 0;
int checks = 0;

void check(char const* p_name, unsigned p_index, bool p_passed)
{
  checks++;
  failures += p_passed ? 0 : 1;
  hal::print<96>(
    *out, "%s %s %u\n", p_passed ? "PASS" : "FAIL", p_name, p_index);
}

hal::usize received(hal::can_transceiver& p_can, hal::u32 p_id, bool p_extended)
{
  auto const before = p_can.receive_count();
  p_can.send({ .id = p_id, .extended = p_extended, .length = 2 });
  hal::sleep_for(3ms);
  return p_can.receive_count() - before;
}

/// Allows p_allowed on one filter, and checks that only p_good gets through
template<typename Filter, typename Allowed>
void try_filter(hal::can_transceiver& p_can, char const* p_name,
                unsigned p_index, Filter p_filter, Allowed p_allowed,
                hal::u32 p_good, hal::u32 p_bad, bool p_extended)
{
  p_filter->allow(p_allowed);
  bool const accepts = received(p_can, p_good, p_extended) == 1;
  bool const rejects = received(p_can, p_bad, p_extended) == 0;
  p_filter->allow(std::nullopt);
  bool const cleared = received(p_can, p_good, p_extended) == 0;
  check(p_name, p_index, accepts and rejects and cleared);
}

template<hal::usize... Index>
void identifiers(hal::can_transceiver& p_can, std::index_sequence<Index...>)
{
  (try_filter(p_can, "ID filter", Index, mm::can_identifier_filter<Index>(),
              hal::u16(0x100 + Index), 0x100 + Index, 0x200 + Index, false),
   ...);
}
template<hal::usize... Index>
void masks(hal::can_transceiver& p_can, std::index_sequence<Index...>)
{
  (try_filter(p_can, "mask filter", Index, mm::can_mask_filter<Index>(),
              hal::can_mask{ .id = hal::u16(0x300 + (Index * 16)),
                             .mask = 0x7F0 },
              0x305 + (Index * 16), 0x405 + (Index * 16), false),
   ...);
}
template<hal::usize... Index>
void extended(hal::can_transceiver& p_can, std::index_sequence<Index...>)
{
  (try_filter(p_can, "extended ID filter", Index,
              mm::can_extended_identifier_filter<Index>(),
              hal::u32(0x0123'4500 + Index), 0x0123'4500 + Index,
              0x0123'4600 + Index, true),
   ...);
}
template<hal::usize... Index>
void extended_masks(hal::can_transceiver& p_can, std::index_sequence<Index...>)
{
  (try_filter(p_can, "extended mask filter", Index,
              mm::can_extended_mask_filter<Index>(),
              hal::can_mask_ext{ .id = hal::u32(0x0200'0000 + (Index << 16)),
                                 .mask = 0x1FFF'0000 },
              0x0200'0042 + (Index << 16), 0x0300'0042 + (Index << 16), true),
   ...);
}

/// Puts CAN1 in loop back mode. The driver keeps it across baud rate changes.
void loop_back()
{
  auto* const mcr = reinterpret_cast<hal::u32 volatile*>(0x4000'6400);
  auto* const msr = reinterpret_cast<hal::u32 volatile*>(0x4000'6404);
  auto* const btr = reinterpret_cast<hal::u32 volatile*>(0x4000'641C);
  *mcr = *mcr | 1U;
  while ((*msr & 1U) == 0) {
  }
  *btr = *btr | (1U << 30U);
  *mcr = *mcr & ~1U;
}
}  // namespace

void application()
{
  static std::array<hal::byte, 32> console_buffer{};
  auto console = mm::console(console_buffer);
  out = &*console;
  hal::write(*console, "MicroMod CAN test\n");
  try {
    auto manager = mm::can_bus_manager();
    loop_back();
    static std::array<hal::can_message, 8> buffer{};
    manager->baud_rate(500'000);
    auto can = mm::can_transceiver(buffer);
    check("baud rate set before the transceiver", 500,
          can->baud_rate().numerical_value_in(hal::hertz::unit) == 500'000);
    check("starts filtered", 0, received(*can, 0x111, false) == 0);
    identifiers(*can, std::make_index_sequence<8>{});
    masks(*can, std::make_index_sequence<8>{});
    extended(*can, std::make_index_sequence<8>{});
    extended_masks(*can, std::make_index_sequence<3>{});
    mm::can_mask_filter<0>()->allow(hal::can_mask{ .id = 0, .mask = 0 });
    mm::can_extended_mask_filter<0>()->allow(
      hal::can_mask_ext{ .id = 0, .mask = 0 });
    check("sniffer's two filters accept every ID", 0,
          (received(*can, 0x7FF, false) == 1) and
            (received(*can, 0, false) == 1) and
            (received(*can, 0x1FFF'FFFF, true) == 1) and
            (received(*can, 0, true) == 1));
  } catch (hal::exception const& p_error) {
    failures++;
    hal::print<64>(
      *console, "FAIL exception %d\n", static_cast<int>(p_error.error_code()));
  }
  hal::print<64>(*console, "done: %d checks, %d failed\n", checks, failures);
  while (true) {
    hal::sleep_for(1s);
  }
}
