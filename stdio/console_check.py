# Flash a .bin over the STM32 serial bootloader, start it, and print what the
# board sends on its console for a few seconds.
import os
import subprocess, sys, time
import serial
port, binary = os.environ["BOARD_PORT"], sys.argv[1]
seconds = float(sys.argv[2]) if len(sys.argv) > 2 else 4
for attempt in range(2):
    r = subprocess.run(["stm32loader", "-e", "-w", "-v", "-B", "-p", port, binary], capture_output=True, text=True)
    if r.returncode == 0:
        break
print("flash:", "ok" if r.returncode == 0 else r.stderr[-300:])
s = serial.Serial(port, 115200, timeout=0.2, rts=False, dtr=False)
s.rts = False
s.dtr = True; time.sleep(0.1); s.dtr = False
data = b""; end = time.time() + seconds
while time.time() < end:
    data += s.read(256)
s.close()
print(repr(data.decode(errors="replace")))
