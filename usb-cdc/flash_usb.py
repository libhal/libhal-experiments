import os
import sys; sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../tools"))
import mm, time
mm.flash(os.environ["WORK"] + "/arm-mcu-cdc/v2/demos/build/stm32f103c8-clang-23/MinSizeRel/usb.bin")
mm.start().close(); time.sleep(3)
