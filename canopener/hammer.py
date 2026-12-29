"""Open the new board's channel and leave it retrying a frame nobody acknowledges."""
import os
import time
import serial
old = serial.Serial(os.environ["OLD_CANOPENER_PORT"], 115200)   # opening leaves it in its bootloader
old.dtr = False
old.rts = False
time.sleep(0.3)
port = serial.Serial()
port.port = os.environ["CANOPENER_PORT"]
port.baudrate = 2000000
port.timeout = 0.2
port.rts = False
port.open()
port.rts = False
port.dtr = True
time.sleep(0.1)
port.dtr = False
time.sleep(0.3)
for command in (b"\r", b"S8\r", b"O\r", b"t1232AABB\r"):
    port.write(command)
    print(command, port.read(8))
old.close()
time.sleep(3600)
