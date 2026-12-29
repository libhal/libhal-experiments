import sys; sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../tools"))
import mm, os, time, serial
from serial.tools import list_ports
def find(timeout=6):
    end = time.time() + timeout
    while time.time() < end:
        for x in list_ports.comports():
            if x.vid == 0x1209 and x.pid == 1: return x.device
        time.sleep(0.1)
    sys.exit("no USB port")
if "noflash" not in sys.argv:
    mm.flash(os.environ["WORK"] + "/arm-mcu-cdc/v2/demos/build/stm32f103c8-clang-23/MinSizeRel/usb.bin")
con = mm.start()
dev = find(); print("port", dev)
def log(title, seconds=1.2):
    print("--", title); print(mm.read_for(con, seconds).decode(errors="replace").strip())
log("not opened")
u = serial.Serial(dev, 115200, timeout=0.5); log("opened 115200")
u.baudrate = 1000000; u.bytesize = 7; u.stopbits = 2; u.parity = "E"; log("1M 7E2")
u.baudrate = 115200; u.bytesize = 8; u.stopbits = 1; u.parity = "N"
u.dtr = False; log("dtr off"); u.dtr = True; u.rts = False; log("rts off"); u.rts = True
for size in (1, 63, 64, 65, 128, 255, 256, 257, 512):
    data = os.urandom(size); u.write(data); got = u.read(size)
    print("echo", size, got == data)
def stream(total):
    data = os.urandom(total); sent = 0; got = bytearray(); u.timeout = 0; start = time.time(); last = start
    while len(got) < total and time.time() - last < 2:
        if sent < total and sent - len(got) < 4096: sent += u.write(data[sent:sent + 512])
        new = u.read(4096)
        if new: got += new; last = time.time()
    t = time.time() - start; u.timeout = 0.5
    print(f"stream {total}: intact {bytes(got) == data}, got {len(got)}, {total / t / 1000:.1f} kB/s each way")
stream(20000); stream(200000)
log("after streams")
# the host opens the port but stops reading while the device keeps writing
u.baudrate = 1200; mm.read_for(con, 0.1); time.sleep(5); log("device writes 12.8 kB/s, host program reads nothing for 5 s", 2.2)
u.reset_input_buffer(); end = time.time() + 2; n = 0
while time.time() < end: n += len(u.read(4096) if u.in_waiting else b"")
print("reading again without sending anything: bytes in 2 s:", n)
u.close(); log("closed while it writes", 3.2)
t0 = time.time(); u = serial.Serial(dev, 1200, timeout=1); first = u.read(64); print("reopened: first bytes", len(first), "after", round(time.time() - t0, 3), "s")
u.baudrate = 115200; time.sleep(0.2); u.reset_input_buffer(); stream(5000); u.close()
# board reset while plugged in
con.dtr = True; time.sleep(0.1); con.dtr = False; time.sleep(1.5); dev = find(); u = serial.Serial(dev, 115200, timeout=0.5)
data = os.urandom(100); u.write(data); print("after a board reset, echo:", u.read(100) == data); log("end")
