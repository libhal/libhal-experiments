import sys; sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../tools"))
import os, mm
mm.flash(mm.DEMOS + "console_loopback.bin")
p = mm.start()
print("banner:", mm.read_for(p, 1.0))
p.write(b"hello micromod"); print("echo:", mm.read_for(p, 0.5))
data = os.urandom(100); p.write(data); got = mm.read_for(p, 0.7)
print("100 random bytes echoed intact:", got == data)
bad = 0
for i in range(50):
    data = os.urandom(100); p.write(data); got = mm.read_for(p, 0.1)
    bad += got != data
print("50 more bursts of 100, bad:", bad)
