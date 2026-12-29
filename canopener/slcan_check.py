import os
import subprocess, sys, time, serial
port, binary = os.environ["BOARD_PORT"], sys.argv[1]
for _ in range(2):
    r = subprocess.run(["stm32loader","-e","-w","-v","-B","-p",port,binary],capture_output=True,text=True)
    if r.returncode == 0: break
print("flash:", "ok" if r.returncode == 0 else r.stderr[-200:])
s = serial.Serial(); s.port, s.baudrate, s.timeout = port, 2000000, 0.3
s.rts = False; s.dtr = False; s.open(); s.dtr = True; time.sleep(0.1); s.dtr = False
time.sleep(0.5); s.read(256)
for c in (b"\r", b"V\r", b"N\r", b"S8\r", b"O\r", b"C\r", b"V\r"):
    s.write(c); print(c, "->", s.read(64))
s.close()
