"""Reset the MicroMod while the analyzer records, then list active channels
and the shortest pulse in each burst."""
import os
import subprocess
import sys
import time
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../tools"))
import mm

SAMPLE_RATE = 12_000_000
raw_path = sys.argv[1]
capture = subprocess.Popen(
    ["sigrok-cli", "--driver", "fx2lafw", "--config", "samplerate=12m",
     "--time", "4000", "-O", "binary", "-o", raw_path],
    stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
time.sleep(1.5)
port = mm.start()
console = mm.read_for(port, 3.5)
port.close()
print(capture.communicate()[0].strip())
text = console.decode(errors="replace")
for line in text.splitlines():
    if "reported" in line or "done" in line or line.startswith("run"):
        print(line)

import numpy
samples = numpy.fromfile(raw_path, dtype="<u2")
print("samples", len(samples), "seconds", len(samples) / SAMPLE_RATE)
for channel in range(16):
    level = (samples >> channel) & 1
    edges = numpy.flatnonzero(numpy.diff(level.astype(numpy.int8))) + 1
    if len(edges) == 0:
        continue
    widths = numpy.diff(edges)
    shortest = widths.min() / 12 if len(widths) else 0
    print(f"D{channel}: {len(edges)} edges, shortest pulse {shortest:.2f} us")
