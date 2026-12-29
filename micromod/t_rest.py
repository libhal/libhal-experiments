import os
import sys; sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../tools"))
import mm
for name, seconds in (("adc", 1.5), ("can_sniffer", 1.5)):
    mm.flash(mm.DEMOS + name + ".bin")
    p = mm.start(); print(name, mm.read_for(p, seconds).decode(errors="replace")); p.close()
