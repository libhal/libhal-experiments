import os
import sys
sys.argv = ["x", os.environ["OLD_CANOPENER_PORT"]]
import time, serial
def open_port(baud):
    port = serial.Serial()
    port.port = sys.argv[1]; port.baudrate = baud; port.timeout = 0.3
    port.parity = serial.PARITY_EVEN
    port.open(); port.dtr = False; port.rts = False
    return port
for trial in range(3):
    port = open_port(115200)
    time.sleep(0.2)
    port.reset_input_buffer()
    port.write(b"\x7f")
    print("freshly opened, 0x7F ->", port.read(4))
    port.close()
    time.sleep(0.3)
