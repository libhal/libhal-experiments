# Flash a FreeRTOS stdio demo, capture it while typing lines, count broken lines.
import os
import re, subprocess, sys, time, serial
port, binary, seconds = os.environ["BOARD_PORT"], sys.argv[1], float(sys.argv[2])
for _ in range(2):
    r = subprocess.run(["stm32loader","-e","-w","-v","-B","-p",port,binary],capture_output=True,text=True)
    if r.returncode == 0: break
print("flash:", "ok" if r.returncode == 0 else r.stderr[-200:])
s = serial.Serial(); s.port, s.baudrate, s.timeout = port, 115200, 0.05
s.rts = False; s.dtr = False; s.open(); s.dtr = True; time.sleep(0.1); s.dtr = False
data, end, typed, nxt = b"", time.time()+seconds, 0, time.time()+1
while time.time() < end:
    data += s.read(512)
    if time.time() > nxt:
        s.write(b"hello %d\r" % typed); typed += 1; nxt = time.time()+1
s.close()
lines = data.decode(errors="replace").split("\n")[:-1]
ok = re.compile(r"\[(red|blue)\] line \d+ stays in one piece|\[(red|blue)\] sleeping for 500 ms|\[echo\] hello \d+|The scheduler isn't running yet, but printf\(\) works|")
bad = [l for l in lines if not ok.fullmatch(l)]
print(f"{len(lines)} lines, {len(bad)} broken, echoes {sum('[echo]' in l for l in lines)}/{typed}")
print("first:", lines[:4]); print("broken examples:", bad[:4])
for t in ("red","blue"):
    n=[int(m[1]) for l in lines if (m:=re.fullmatch(rf"\[{t}\] line (\d+) stays in one piece",l))]
    print(t, "numbers", n[:1], "to", n[-1:], "missing", (n[-1]-n[0]+1-len(n)) if n else None)
