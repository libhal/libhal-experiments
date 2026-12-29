"""Send random bursts at the serial_interrupt demo and check that every byte comes back."""
import random, sys, time, serial
port = sys.argv[1]; seconds = float(sys.argv[2]) if len(sys.argv) > 2 else 20
s = serial.Serial(); s.port = port; s.baudrate = 115200; s.timeout = 0.5; s.rts = False; s.dtr = False; s.open()
s.dtr = True; time.sleep(0.1); s.dtr = False; time.sleep(0.6)
print("banner:", s.read(200)); random.seed(1)
sent = bad = bursts = 0; end = time.time() + seconds
while time.time() < end:
    data = bytes(random.randrange(256) for _ in range(random.choice([1, 2, 31, 63, 64, 65, 100, 127])))
    s.write(data); back = s.read(len(data)); bursts += 1; sent += len(data)
    if back != data: bad += 1; print("MISMATCH", len(data), len(back))
    time.sleep(random.random() * 0.01)
print(f"bursts {bursts}, bytes {sent}, bad bursts {bad}")
