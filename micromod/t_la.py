import os
import sys; sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../tools"))
import subprocess, mm
name, seconds, rate = sys.argv[1], float(sys.argv[2]), sys.argv[3]
mm.flash(mm.DEMOS + name + ".bin")
p = mm.start()
print("console:", mm.read_for(p, 1.0)[:300])
out = os.environ["WORK"] + f"/hw/{name}.bin.cap"
la = subprocess.Popen(["sigrok-cli", "--driver", "fx2lafw", "-c", "samplerate=" + rate,
                       "--time", str(int(seconds * 1000)), "-O", "binary", "-o", out],
                      stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
text = mm.read_for(p, seconds + 1.5)
print("sigrok:", la.communicate()[0][:300])
print("console:", text[:500])
data = open(out, "rb").read()
import array
words = array.array("H"); words.frombytes(data[:len(data) // 2 * 2])
print("samples", len(words))
previous = words[0]; rises = [0] * 16; high = [0] * 16
for w in words:
    changed = w & ~previous
    if changed:
        for bit in range(16):
            rises[bit] += (changed >> bit) & 1
    previous = w
step = max(1, len(words) // 200000)
sample = words[::step]
for bit in range(16):
    high = sum((w >> bit) & 1 for w in sample) / len(sample)
    print(f"D{bit}: rising edges {rises[bit]}, high {high:.1%}")
