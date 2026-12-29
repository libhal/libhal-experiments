import os
import sys; sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../tools"))
import mm, time, serial
from serial.tools import list_ports
con = mm.start(); time.sleep(3)
dev = [x.device for x in list_ports.comports() if x.vid == 0x1209 and x.pid == 1][0]
u = serial.Serial(dev, 1200, timeout=0.5); time.sleep(5); u.reset_input_buffer()
n = 0; end = time.time() + 2
while time.time() < end: n += len(u.read(4096) if u.in_waiting else b"")
print("polling in_waiting only:", n)
print("one blocking read(1):", len(u.read(1)))
n = 0; end = time.time() + 1
while time.time() < end: n += len(u.read(4096) if u.in_waiting else b"")
print("polling again:", n)
