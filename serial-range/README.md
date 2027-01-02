# serial_range

For [libhal-util#192](https://github.com/libhal/libhal-util/pull/192).

Checks `hal::serial_range`, a range over the bytes that a serial port receives,
on a real UART. `serial_range.cpp` runs on the board and answers commands.
`serial_range.py` runs on the computer, sends them, and checks each answer. It
takes about a minute.

It runs everything twice: once where the range checks the port every
millisecond, and once where it sleeps until `hal::stm32f1::usart::interrupt`
reports received bytes.

| Check | How |
| --- | --- |
| Messages that arrive in pieces | JSON with random numbers, sent in pieces of 1 to 20 bytes with pauses of up to 20 ms |
| Messages longer than the 128-byte receive buffer | 1 to 600 random bytes, with a checksum |
| Time limit | Waits for a byte that is never sent |
| Lost bytes | Sends 300 bytes while the board isn't reading, then a normal message |

## Results

2027-01-02, STM32F103C8 at 72 MHz, 115,200 baud, LLVM 23, `MinSizeRel`.

| | Every millisecond | Interrupt |
| --- | --- | --- |
| Messages in 20 s, all answered correctly | 232 | 242 |
| Time until `hal::timed_out`, for a limit of 500 ms | 500 ms | 500 ms |
| Lost bytes throw `hal::no_buffer_space` | Yes | Yes |
| The next message after lost bytes is correct | Yes | Yes |

With libhal-arm-mcu 2.0.0-alpha.24, the interrupt part fails. The driver's
`std::ignore = uart_reg.data` never reads the register, so the USART's idle
status stays set, and its interrupt runs again and again until the next byte
arrives. The results above are with that line changed to
`[[maybe_unused]] u32 const data = uart_reg.data;`.

## Running it

Build `serial_range.cpp` as a libhal-arm-mcu demo, flash it, and run the script:

```sh
export BOARD_PORT=<the board's serial port>
python3 tools/run_board.py serial_range.bin 1
python3 serial-range/serial_range.py
```
