"""Flash can_wave, record it, and time each frame's bits on D0 (RX) and D1 (TX)."""
import os
import subprocess
import sys
import time
import numpy
import mm

label = sys.argv[1]
folder = os.environ["WORK"] + "/hw/"
mm.flash(folder + label + "/can_wave.bin")
raw_path = folder + "wave_" + label + ".bin"
capture = subprocess.Popen(
    ["sigrok-cli", "--driver", "fx2lafw", "--config", "samplerate=12m",
     "--time", "3000", "-O", "binary", "-o", raw_path])
time.sleep(1.5)
port = mm.start()
console = mm.read_for(port, 2.0)
port.close()
capture.wait()
print(console.decode(errors="replace").strip())

samples = numpy.fromfile(raw_path, dtype="<u2")
for channel, name in [(0, "RX"), (1, "TX")]:
    level = ((samples >> channel) & 1).astype(numpy.int8)
    edges = numpy.flatnonzero(numpy.diff(level)) + 1
    if len(edges) == 0:
        print(name, "no edges")
        continue
    # Frames are at least 20 ms apart, so a 5 ms gap separates them
    breaks = numpy.flatnonzero(numpy.diff(edges) > 60_000) + 1
    for burst in numpy.split(edges, breaks):
        widths = numpy.diff(burst) / 12
        if len(widths) < 40:
            print(name, f"burst of {len(burst)} edges at {burst[0] / 12e3:.1f} ms")
            continue
        shortest = numpy.median(numpy.sort(widths)[:len(widths) // 2])
        single = widths[widths < (1.5 * shortest)]
        print(name, f"{len(burst)} edges at {burst[0] / 12e3:.1f} ms,",
              f"bit {single.mean():.3f} us = {1000 / single.mean():.1f} kbit/s,",
              f"low to last edge {(burst[-1] - burst[0]) / 12:.1f} us")
