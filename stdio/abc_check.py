import os
import re, subprocess, sys, time, serial
port, binary = os.environ["BOARD_PORT"], sys.argv[1]
for _ in range(2):
    r = subprocess.run(["stm32loader","-e","-w","-v","-B","-p",port,binary],capture_output=True,text=True)
    if r.returncode == 0: break
s = serial.Serial(); s.port, s.baudrate, s.timeout = port, 115200, 0.1
s.rts = False; s.dtr = False; s.open(); s.dtr = True; time.sleep(0.1); s.dtr = False
data = b""; end = time.time()+5; sent = 0
while time.time() < end:
    data += s.read(512)
    if sent < data.count(b"type\n"): s.write([b"abc", b"def", b"ghi"][sent % 3]); sent += 1
s.close()
print("flash", r.returncode, set(l for l in data.decode(errors="replace").split("\n") if l.startswith("read")))
