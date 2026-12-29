import os
import subprocess, sys, time, serial
port, binary = os.environ["BOARD_PORT"], sys.argv[1]
for _ in range(2):
    r = subprocess.run(["stm32loader","-e","-w","-v","-B","-p",port,binary],capture_output=True,text=True)
    if r.returncode == 0: break
print("flash:", "ok" if r.returncode == 0 else r.stderr[-200:])
s = serial.Serial(); s.port, s.baudrate, s.timeout = port, 115200, 0.1
s.rts = False; s.dtr = False; s.open(); s.dtr = True; time.sleep(0.1); s.dtr = False
data, end, typed = b"", time.time()+6, False
while time.time() < end:
    data += s.read(512)
    if not typed and b"type\n" in data:
        s.write(b"abc"); typed = True
s.close()
print(data.decode(errors="replace"))
