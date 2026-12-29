"""Flash a .bin over the HALbORD's serial port and print the console."""
import os
import subprocess, sys, time, serial
port, image, seconds = os.environ["BOARD_PORT"], sys.argv[1], float(sys.argv[2])
resets = int(sys.argv[3]) if len(sys.argv) > 3 else 1
if image != "-":
    for attempt in range(4):
        r = subprocess.run(["stm32loader", "-e", "-w", "-v", "-B", "-p", port, image], capture_output=True, text=True)
        if r.returncode == 0: break
    else: sys.exit("flash failed: " + r.stdout[-400:] + r.stderr[-400:])
    print("flashed, attempt", attempt + 1)
for _ in range(resets):
    s = serial.Serial(); s.port, s.baudrate, s.timeout, s.rts, s.dtr = port, 115200, 0.2, False, False
    s.open(); s.dtr = True; time.sleep(0.1); s.reset_input_buffer(); s.dtr = False
    end = time.time() + seconds; out = b""
    while time.time() < end and b"\ndone" not in out: out += s.read(4096)
    s.close(); print(out.decode(errors="replace"))
