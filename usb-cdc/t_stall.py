import sys; sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../tools"))
import mm, time, serial, os
from serial.tools import list_ports
con = mm.start(); time.sleep(3)
dev = [x.device for x in list_ports.comports() if x.vid == 0x1209 and x.pid == 1][0]
def rate(u, seconds):
    n = 0; end = time.time() + seconds
    while time.time() < end: n += len(u.read(u.in_waiting or 1))
    return n
for idle in (0, 0.5, 2, 5):
    for flush in (False, True):
        u = serial.Serial(dev, 1200, timeout=0.05)
        time.sleep(idle); waiting = u.in_waiting
        if flush: u.reset_input_buffer()
        a = rate(u, 1); b = rate(u, 1)
        extra = ""
        if b == 0:
            u.write(b"x"); extra = f" after a write from the host: {rate(u, 1)}"
            if extra.endswith(" 0"):
                u.baudrate = 2400; u.baudrate = 1200; extra += f", after a baud change: {rate(u, 1)}"
        print(f"idle {idle}s flush {flush}: waiting {waiting}, then {a}, {b} bytes/s{extra}")
        u.close(); time.sleep(0.3)
print(mm.read_for(con, 0.1)[-300:].decode(errors="replace"))
