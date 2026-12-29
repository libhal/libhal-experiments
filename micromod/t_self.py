import os
import sys; sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../tools"))
import time, mm
mm.flash(sys.argv[1])
for group in sys.argv[2]:
    p = mm.start(); mm.read_for(p, 0.4); p.write(group.encode())
    data = b""; end = time.time() + 8; stamps = []
    while time.time() < end and b"done" not in data:
        new = p.read(1) + p.read(p.in_waiting)
        if b"tick" in new: stamps.append(time.time())
        data += new
        if group == "l" and data.count(b"selftest") > 0: break
    print("==", group); print(data.decode(errors="replace").strip())
    if stamps: print("tick spacing (s):", [round(b - a, 3) for a, b in zip(stamps, stamps[1:])])
    p.close()
