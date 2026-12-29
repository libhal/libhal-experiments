import os
import sys
import time
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../tools"))
import mm

mm.flash(os.environ["WORK"] + "/can-hw/v2/demos/build/"
         "stm32f103c8-clang-23/MinSizeRel/can_selftest.bin")
port = mm.start()
data = b""
end = time.time() + 20
while time.time() < end and b"done:" not in data:
    data += port.read(4096)
data += mm.read_for(port, 0.3)
port.close()
print(data.decode(errors="replace"))
