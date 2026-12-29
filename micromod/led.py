import os
import sys, time
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../tools"))
import mm
from pyocd.core.helpers import ConnectHelper
name, wait, seconds = sys.argv[1], float(sys.argv[2]), float(sys.argv[3])
mm.flash(mm.DEMOS + name + ".bin")
p = mm.start(); print(mm.read_for(p, 0.6))
with ConnectHelper.session_with_chosen_probe(unique_id=os.environ["PROBE"],
        target_override="stm32f103c8", connect_mode="attach", options={"frequency": 1000000}) as s:
    t = s.target
    time.sleep(wait)
    start = time.time(); last = None; changes = []
    while time.time() - start < seconds:
        t.halt(); v = (t.read32(0x4001100C) >> 13) & 1
        crh = t.read32(0x40011004); clk = t.read32(0x40021004); t.resume()
        if v != last: changes.append((round(time.time() - start, 2), v)); last = v
        time.sleep(0.01)
    print(name, "PC13 changes", changes, "CRH", hex(crh), "RCC_CFGR", hex(clk))
    t.halt(); t.write32(0xE000EDF0, 0xA05F0000)
