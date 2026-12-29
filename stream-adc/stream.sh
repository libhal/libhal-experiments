#!/bin/zsh
# build the scratch stream test, flash it, print its console until DONE
S=${WORK:?}
cd $S/stream-hw
conan build . -pr:a hal/tc/llvm-23 -pr:h hal/mcu/stm32f103c8 -pr:h $S/lhlatest.profile -c:b tools.apple:sdk_path=/Library/Developer/CommandLineTools/SDKs/MacOSX26.5.sdk > $S/hwb.log 2>&1 || { grep -nE "error:|CMake Error" $S/hwb.log | head; exit 1; }
cd $S/hw
python3 - <<'PY'
import os
import time
import mm
mm.flash(os.environ["WORK"] + "/stream-hw/build/stm32f103c8-clang-23/MinSizeRel/stream_adc.bin")
port = mm.start()
data = b""
end = time.time() + 60
while time.time() < end and b"DONE" not in data:
    data += port.read(4096)
print(data.decode(errors="replace"))
PY
