module arm_mcu_demos;

import std;
import hal;
import hal.util;
import hal.arm_mcu.stm32f1;

using namespace std::chrono_literals;

namespace {
hal::serial* console_pointer = nullptr;
int failures = 0;
int checks = 0;

void check(char const* p_name, bool p_passed)
{
  checks++;
  if (not p_passed) {
    failures++;
  }
  hal::print<128>(
    *console_pointer, "%s %s\n", p_passed ? "PASS" : "FAIL", p_name);
}

struct counter final : hal::can_receive_callback
{
  void callback(hal::can_message const& p_message) noexcept override
  {
    count = count + 1;
    last_id = p_message.id;
  }
  hal::u32 volatile count = 0;
  hal::u32 volatile last_id = 0;
};

hal::can_message standard(hal::u32 p_id)
{
  return { .id = p_id,
           .length = 8,
           .payload = { 0xAA, 0xBB, 0xCC, 0xDD, 0xDE, 0xAD, 0xBE, 0xEF } };
}

hal::can_message extended(hal::u32 p_id)
{
  auto message = standard(p_id);
  message.extended = true;
  return message;
}

/// How many messages arrive after sending p_message
hal::usize received(hal::can_transceiver& p_can,
                    hal::can_message const& p_message)
{
  auto const before = p_can.receive_count();
  p_can.send(p_message);
  hal::sleep_for(5ms);
  return p_can.receive_count() - before;
}

void selftest()
{
  using can = hal::stm32f1::can;
  static hal::no_op_lock lock;
  hal::stm32f1::can_settings const settings{
    .pins = hal::stm32f1::can_pins::pb9_pb8, .loop_back = true
  };

  can can1(lock, settings);

  // The bus is set up before any receive buffer exists
  can::bus_manager bus_manager(can1);
  bus_manager.baud_rate(500'000);

  bool threw = false;
  try {
    can::transceiver empty(can1, {});
  } catch (hal::argument_out_of_domain const&) {
    threw = true;
  }
  check("an empty buffer throws argument_out_of_domain", threw);

  std::array<hal::can_message, 16> buffer{};
  std::optional<can::transceiver> transceiver;
  transceiver.emplace(can1, buffer);
  check("baud rate set before the transceiver existed",
        transceiver->baud_rate().numerical_value_in(hal::hertz::unit) ==
          500'000);

  threw = false;
  try {
    can::transceiver second(can1, buffer);
  } catch (hal::device_or_resource_busy const&) {
    threw = true;
  }
  check("a second transceiver throws device_or_resource_busy", threw);

  check("starts filtered: nothing received",
        received(*transceiver, standard(0x111)) == 0);

  can::identifier_filters identifiers(can1);
  identifiers[0].allow(0x111);
  check("ID filter lets 0x111 through",
        received(*transceiver, standard(0x111)) == 1);
  auto const& message = buffer[(transceiver->receive_count() - 1) % 16];
  auto const sent = standard(0x111);
  check("received message matches the sent one",
        (message.id == sent.id) and (message.length == sent.length) and
          (message.payload == sent.payload) and (not message.extended));
  check("ID filter blocks 0x222",
        received(*transceiver, standard(0x222)) == 0);
  identifiers[0].allow(std::nullopt);
  check("cleared ID filter blocks 0x111",
        received(*transceiver, standard(0x111)) == 0);

  {
    can::mask_filters masks(can1);
    masks[0].allow(hal::can_mask{ .id = 0x120, .mask = 0x7F0 });
    check("mask filter lets 0x125 through",
          received(*transceiver, standard(0x125)) == 1);
    check("mask filter blocks 0x135",
          received(*transceiver, standard(0x135)) == 0);
  }
  check("destroyed filter bank blocks 0x125",
        received(*transceiver, standard(0x125)) == 0);
  {
    can::extended_identifier_filters filters(can1,
                                             hal::stm32f1::can_fifo::select2);
    filters[1].allow(0x0123'4567);
    check("extended ID filter (FIFO 1) lets its ID through",
          received(*transceiver, extended(0x0123'4567)) == 1);
    check("extended ID filter blocks another ID",
          received(*transceiver, extended(0x0123'4568)) == 0);
  }
  {
    can::extended_mask_filter filter(can1);
    filter[0].allow(
      hal::can_mask_ext{ .id = 0x0222'0000, .mask = 0x1FFF'0000 });
    check("extended mask filter lets 0x02220005 through",
          received(*transceiver, extended(0x0222'0005)) == 1);
    check("extended mask filter blocks 0x02230005",
          received(*transceiver, extended(0x0223'0005)) == 0);
  }

  bus_manager.filter_mode(hal::can_message_acceptance::all);
  check("mode all receives a standard message",
        received(*transceiver, standard(0x7AB)) == 1);
  check("mode all receives an extended message",
        received(*transceiver, extended(0x1ABC'DEF0)) == 1);
  bus_manager.filter_mode(hal::can_message_acceptance::none);
  check("mode none receives nothing",
        received(*transceiver, standard(0x7AB)) == 0);
  bus_manager.filter_mode(hal::can_message_acceptance::filtered);
  check("back to filtered receives nothing",
        received(*transceiver, standard(0x7AB)) == 0);
  bus_manager.filter_mode(hal::can_message_acceptance::all);

  for (hal::u32 const rate :
       { 100'000U, 125'000U, 250'000U, 500'000U, 1'000'000U }) {
    bus_manager.baud_rate(rate);
    auto const reported =
      transceiver->baud_rate().numerical_value_in(hal::hertz::unit);
    bool const arrived = received(*transceiver, standard(0x100)) == 1;
    hal::print<64>(
      *console_pointer, "  %u bit/s: ", static_cast<unsigned>(rate));
    check("baud rate reported, message received",
          (reported == rate) and arrived);
  }

  bus_manager.baud_rate(100'000);
  auto const before = transceiver->receive_count();
  for (hal::u32 i = 0; i < 12; i++) {
    transceiver->send(standard(0x200 + i));
  }
  hal::sleep_for(30ms);
  bool in_order = (transceiver->receive_count() - before) == 12;
  for (hal::u32 i = 0; i < 12; i++) {
    in_order = in_order and (buffer[(before + i) % 16].id == (0x200 + i));
  }
  check("12 messages back to back arrive in order", in_order);

  {
    counter callback;
    can::interrupt interrupt(can1);
    auto const subscription = interrupt.on_receive(callback);
    auto const stored = transceiver->receive_count();
    transceiver->send(standard(0x321));
    hal::sleep_for(5ms);
    check("callback runs and the message is stored",
          (callback.count == 1) and (callback.last_id == 0x321) and
            (transceiver->receive_count() == (stored + 1)));

    // At 100 kbit/s the frame takes over 1 ms, so it arrives after the
    // transceiver is gone
    transceiver->send(standard(0x322));
    transceiver.reset();
    hal::sleep_for(5ms);
    check("callback runs without a transceiver",
          (callback.count == 2) and (callback.last_id == 0x322));
  }

  transceiver.emplace(can1, buffer);
  check("a new transceiver works, starting at 0 received",
        (transceiver->receive_count() == 0) and
          (received(*transceiver, standard(0x111)) == 1));
}
}  // namespace

void application()
{
  auto console = resources::console();
  console_pointer = &*console;
  hal::write(*console, "CAN loopback test\n");
  for (int run = 1; run <= 2; run++) {
    hal::print<32>(*console, "run %d\n", run);
    try {
      selftest();
    } catch (hal::exception const& p_error) {
      failures++;
      hal::print<64>(*console,
                     "FAIL: hal::exception, errc %d\n",
                     static_cast<int>(p_error.error_code()));
    }
  }
  hal::print<64>(*console, "done: %d checks, %d failed\n", checks, failures);
  while (true) {
    hal::sleep_for(1s);
  }
}
