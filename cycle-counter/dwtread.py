import os
import sys,time
from pyocd.core.helpers import ConnectHelper
A=int(open(os.environ["WORK"] + '/dwt-addr').read(),16)
with ConnectHelper.session_with_chosen_probe(unique_id=os.environ["PROBE"], target_override='stm32f103c8', connect_mode='attach') as s:
    t=s.target
    g=[t.read32(A+4*k) for k in range(4)]
    print(f"time={time.time():.2f} demcr={g[0]:#x} loops={g[1]} trcena_cleared={g[2]} cyccnt={g[3]}  live DEMCR now={t.read32(0xE000EDFC):#x}")
