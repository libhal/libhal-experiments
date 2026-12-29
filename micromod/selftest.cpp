#include <cinttypes>
import std;
import hal;
import hal.util;
import hal.micromod;
namespace mm = hal::micromod;
using namespace std::chrono_literals;
namespace {
std::array<hal::byte, 64> console_buffer{};
hal::serial* out = nullptr;

std::uint32_t volatile& reg(std::uintptr_t a) { return *reinterpret_cast<std::uint32_t volatile*>(a); }
constexpr std::uintptr_t gpio_a = 0x40010800, gpio_b = 0x40010C00, gpio_c = 0x40011000;
bool idr(std::uintptr_t g, int pin) { return (reg(g + 8) >> pin) & 1U; }
void mode(std::uintptr_t g, int pin, unsigned nibble) {
  auto& r = reg(g + ((pin > 7) ? 4 : 0)); auto const s = (pin % 8) * 4;
  r = (r & ~(0xFU << s)) | (nibble << s);
}
void pull(std::uintptr_t g, int pin, bool up) { reg(g + 0x10) = up ? (1U << pin) : (1U << (pin + 16)); }
void wait(hal::time_duration d) { auto c = mm::uptime_clock(); auto const e = hal::future_deadline(*c, d); while (c->uptime() < e) {} }
struct where { std::uintptr_t g; int pin; };
constexpr std::array<where, 9> g_pins{ { { gpio_a, 0 }, { gpio_a, 15 }, { gpio_b, 3 }, { gpio_b, 4 }, { gpio_b, 12 }, { gpio_b, 13 }, { gpio_b, 14 }, { gpio_b, 15 }, { gpio_c, 13 } } };

template<class F> void check(char const* name, F f) {
  try { hal::print<96>(*out, "%s: %s\n", name, f() ? "ok" : "FAIL"); }
  catch (hal::exception const& e) { hal::print<96>(*out, "%s: threw errc %d\n", name, static_cast<int>(e.error_code())); }
}
struct counter final : hal::edge_triggered_callback {
  void callback(bool s) noexcept override { if (s) { highs = highs + 1; } else { lows = lows + 1; } }
  int volatile highs = 0; int volatile lows = 0;
};
bool edges(hal::edge_triggered_interrupt& p, where w) {
  static std::array<counter, 12> counters; static int next = 0;
  auto& c = counters[next++];
  p.configure({ .trigger = hal::edge_triggered_interrupt::edge_trigger::both });
  mode(w.g, w.pin, 8); pull(w.g, w.pin, true); wait(1ms);
  auto sub = p.on_trigger(c);
  for (int i = 0; i < 5; i++) { pull(w.g, w.pin, false); wait(1ms); pull(w.g, w.pin, true); wait(1ms); }
  hal::print<64>(*out, "  rises %d, falls %d\n", c.highs, c.lows);
  return c.highs == 5 and c.lows == 5;
}
bool uart_loop(hal::serial& s, std::uintptr_t usart) {
  reg(usart + 0x14) = reg(usart + 0x14) | (1U << 3);  // CR3 HDSEL: RX internally tied to TX
  wait(1ms);
  auto const before = s.receive_count();
  std::array<hal::byte, 5> const d{ 0x55, 0xAA, 1, 2, 0xFE };
  s.write(mem::scatter_span<hal::byte const>{ d });
  wait(5ms);
  auto const b = s.receive_buffer(); bool good = (s.receive_count() - before) == 5;
  for (int i = 0; i < 5; i++) good = good and b[before + i] == d[i];
  hal::print<64>(*out, "  received %u\n", unsigned(s.receive_count() - before));
  return good;
}
bool pwm(hal::pwm16& p, int pin, unsigned hz) {
  p.frequency(hz * mp_units::si::unit_symbols::Hz);
  bool good = true;
  for (hal::u16 pct : { 25, 50, 90 }) {
    p.channels()[0].duty_cycle(hal::scale{ pct, 100 }); wait(5ms);
    auto c = mm::uptime_clock(); auto const end = hal::future_deadline(*c, 100ms);
    unsigned high = 0, total = 0, rises = 0; bool last = idr(gpio_a, pin);
    while (c->uptime() < end) { bool v = idr(gpio_a, pin); high += v; total++; rises += (v and not last); last = v; }
    unsigned const measured = (high * 1000U) / total;
    hal::print<96>(*out, "  %u%%: high %u.%u%%, %u Hz\n", pct, measured / 10, measured % 10, rises * 10);
    good = good and measured + 25 > pct * 10U and measured < pct * 10U + 25 and rises * 10 > hz * 98 / 100 and rises * 10 < hz * 102 / 100;
  }
  return good;
}
}  // namespace
void application() {
  auto console = mm::console(console_buffer); out = &*console;
  hal::write(*console, "selftest\n");
  while (console->receive_count() == 0) {}
  char const group = static_cast<char>(console->receive_buffer()[0]);
  if (group == 'o') {
    std::array<hal::output_pin*, 9> pins{ &*mm::output_g0(), &*mm::output_g1(), &*mm::output_g2(), &*mm::output_g3(), &*mm::output_g4(), &*mm::output_g5(), &*mm::output_g6(), &*mm::output_g7(), &*mm::output_g8() };
    for (int i = 0; i < 9; i++) {
      hal::print<16>(*console, "g%d ", i);
      check("output", [&] { auto w = g_pins[i]; pins[i]->level(true); wait(1ms); bool h = idr(w.g, w.pin); pins[i]->level(false); wait(1ms); bool l = idr(w.g, w.pin); pins[i]->level(true); return h and not l; });
    }
  } else if (group == 'i') {
    std::array<hal::input_pin*, 9> pins{ &*mm::input_g0(), &*mm::input_g1(), &*mm::input_g2(), &*mm::input_g3(), &*mm::input_g4(), &*mm::input_g5(), &*mm::input_g6(), &*mm::input_g7(), &*mm::input_g8() };
    for (int i = 0; i < 9; i++) {
      hal::print<16>(*console, "g%d ", i);
      check("input", [&] { auto w = g_pins[i]; mode(w.g, w.pin, 8); pull(w.g, w.pin, true); wait(1ms); bool h = pins[i]->level(); pull(w.g, w.pin, false); wait(1ms); bool l = pins[i]->level(); return h and not l; });
    }
  } else if (group == 'e') {
    using getter = hal::static_ref<hal::edge_triggered_interrupt> (*)();
    std::array<getter, 9> const pins{ mm::interrupt_g0, mm::interrupt_g1, mm::interrupt_g2, mm::interrupt_g3, mm::interrupt_g4, mm::interrupt_g5, mm::interrupt_g6, mm::interrupt_g7, mm::interrupt_g8 };
    for (int i = 0; i < 9; i++) { hal::print<16>(*console, "g%d ", i); check("interrupt", [&] { return edges(*pins[i](), g_pins[i]); }); }
  } else if (group == 'q') {
    check("i2c interrupt pin", [] { return edges(*mm::i2c_interrupt_pin(), { gpio_b, 5 }); });
  } else if (group == 'l') {
    check("led", [] { auto l = mm::led(); l->level(true); wait(1ms); bool h = idr(gpio_c, 13); l->level(false); wait(1ms); return h and not idr(gpio_c, 13); });
    for (int i = 0; i < 4; i++) { hal::print<16>(*out, "tick %d\n", i); hal::sleep_for(1s); }
    hal::write(*console, "reset\n"); wait(10ms); mm::reset();
  } else if (group == 'u') {
    static std::array<hal::byte, 32> b1{}, b2{};
    check("uart1", [] { return uart_loop(*mm::uart1(b1), 0x40004400); });
    check("uart2", [] { return uart_loop(*mm::uart2(b2), 0x40004800); });
  } else if (group == 'p') {
    check("pwm0", [] { return pwm(*mm::pwm0(), 8, 1000); });
    check("pwm1", [] { return pwm(*mm::pwm1(), 1, 20000); });
    check("pwm0 again", [] { return pwm(*mm::pwm0(), 8, 50); });
  } else if (group == 's') {
    check("spi read", [] {
      auto bus = mm::spi(); bus->configure({ .clock_rate = 1 * mp_units::si::unit_symbols::MHz });
      std::array<hal::byte, 4> high{}, low{};
      mode(gpio_a, 6, 8); pull(gpio_a, 6, true); wait(1ms); bus->transfer({}, { high });
      pull(gpio_a, 6, false); wait(1ms); bus->transfer({}, { low });
      hal::print<64>(*out, "  SDI high 0x%02X, low 0x%02X\n", high[2], low[2]);
      return high == std::array<hal::byte, 4>{ 255, 255, 255, 255 } and low == std::array<hal::byte, 4>{};
    });
  } else if (group == 'a') {
    check("adc pulls", [] {
      auto a0 = mm::a0(); auto a1 = mm::a1(); bool good = true;
      for (int pin = 0; pin < 2; pin++) {
        mode(gpio_b, pin, 8); pull(gpio_b, pin, true); wait(20ms); unsigned h = (pin ? a1 : a0)->read();
        pull(gpio_b, pin, false); wait(20ms); unsigned l = (pin ? a1 : a0)->read();
        hal::print<64>(*out, "  a%d: pulled up %u, down %u\n", pin, h, l); good = good and h > 45000 and l < 20000;
      }
      return good;
    });
  } else if (group == 'c') {
    check("can filter before transceiver (must throw)", [] { try { std::ignore = mm::can_mask_filter0(); return false; } catch (hal::argument_out_of_domain const&) { return true; } });
    static std::array<hal::can_message, 8> cb{};
    check("can loopback", [] {
      auto can = mm::can_transceiver(cb); auto bus = mm::can_bus_manager(); bus->baud_rate(1'000'000);
      constexpr std::uintptr_t c = 0x40006400;
      reg(c) = reg(c) | 1U; while ((reg(c + 4) & 1U) == 0) {}
      reg(c + 0x1C) = reg(c + 0x1C) | (3U << 30);
      reg(c) = reg(c) & ~1U; wait(5ms);
      hal::print<64>(*out, "  MSR 0x%lx BTR 0x%lx\n", static_cast<unsigned long>(reg(c + 4)), static_cast<unsigned long>(reg(c + 0x1C)));
      auto const before = can->receive_count();
      can->send({ .id = 0x123, .length = 3, .payload = { 7, 8, 9 } });
      can->send({ .id = 0x1ABCDEF, .extended = true, .length = 1, .payload = { 4 } });
      wait(5ms);
      hal::print<64>(*out, "  accepted all: %u\n", unsigned(can->receive_count() - before));
      auto const b = can->receive_buffer();
      bool good = can->receive_count() - before == 2 and b[before].id == 0x123 and b[before].length == 3 and b[before].payload[2] == 9 and b[before + 1].id == 0x1ABCDEF;
      // now with one filter from each bank type
      bus->filter_mode(hal::can_bus_manager::can_message_acceptance::filtered);
      mm::can_identifier_filter5()->allow(0x200);
      mm::can_mask_filter3()->allow({ { .id = 0x300, .mask = 0x7F0 } });
      auto const f = can->receive_count();
      for (hal::u32 id : { 0x123U, 0x200U, 0x305U, 0x315U, 0x201U }) { can->send({ .id = id, .length = 0 }); wait(1ms); }
      wait(5ms);
      hal::print<96>(*out, "  filtered: %u, ids 0x%lx 0x%lx\n", unsigned(can->receive_count() - f), static_cast<unsigned long>(b[f].id), static_cast<unsigned long>(b[f + 1].id));
      return good and can->receive_count() - f == 2 and b[f].id == 0x200 and b[f + 1].id == 0x305;
    });
  }
  hal::write(*console, "done\n");
  while (true) { hal::sleep_for(1s); }
}
