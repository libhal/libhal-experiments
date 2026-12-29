"""Compare the crystal and the CPU clock with this computer's clock."""
import os
import re, serial, time
s = serial.Serial(); s.port, s.baudrate, s.timeout, s.rts, s.dtr = os.environ["BOARD_PORT"], 115200, 1, False, False
s.open(); s.dtr = True; time.sleep(.1); s.reset_input_buffer(); s.dtr = False
first = None; end = time.time() + 38
while time.time() < end:
    line = s.readline(); now = time.perf_counter()
    m = re.match(rb"mark (\d+) (\d+)", line)
    if not m: continue
    v = (now, int(m[1]), int(m[2]))
    if first is None: first = v; continue
    last = v
dt = last[0] - first[0]
print(f"{dt:.3f} s: crystal {(last[1]-first[1])/dt:.2f} Hz, cpu {(last[2]-first[2])/dt/1e6:.5f} MHz")
