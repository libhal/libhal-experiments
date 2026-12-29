"""Repeat what the page's Auto mode does with the old firmware's board."""
import sys
import time
import serial

PATH = sys.argv[1]


def open_port(baud):
    # Like the page: open, then set DTR and RTS low
    port = serial.Serial()
    port.port = PATH
    port.baudrate = baud
    port.timeout = 0.2
    port.exclusive = True
    port.open()
    port.dtr = False
    port.rts = False
    return port


def reset_into_firmware(port):
    # Like the page's onConnect (RTS is inverted there, so it stays low)
    time.sleep(0.2)
    port.rts = False
    port.dtr = True
    time.sleep(0.2)
    port.dtr = False
    time.sleep(0.2)


def ask(port, label):
    port.reset_input_buffer()
    port.write(b"\r\r\r\rV\r")
    print(f"  {label}: {port.read(64)}")


print("1. connect at 2,000,000 and reset, as the page does")
port = open_port(2000000)
reset_into_firmware(port)
ask(port, "V at 2,000,000")
port.close()

print("2. reopen at 115,200 without a reset, as changeBaudRate() does")
port = open_port(115200)
ask(port, "V at 115,200")
port.reset_input_buffer()
port.write(b"\x7f")
print(f"  0x7F, which only the ROM bootloader answers with 0x79: {port.read(4)}")

print("3. the same, after a reset")
reset_into_firmware(port)
ask(port, "V at 115,200")
port.close()
