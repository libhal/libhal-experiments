"""Decode APA102 updates (D10 clock, D11 data, D13 select): apa_analyze.py <raw>"""
import collections
import re
import sys

NS = 1000 / 12
high = open(sys.argv[1], "rb").read()[1::2]
clock = high.translate(bytes(v >> 2 & 1 for v in range(256)))
data = high.translate(bytes(v >> 3 & 1 for v in range(256)))
select = high.translate(bytes(v >> 5 & 1 for v in range(256)))
print("select idles", "high" if select.count(1) > len(select) / 2 else "low")
selections = [(m.start(), m.end()) for m in re.finditer(rb"\x00+", select) if m.start() > 0 and m.end() < len(select)]
print("selections", len(selections))
periods, setups, holds = [], [], []
seen = collections.Counter()
for start, end in selections:
    window = clock[start:end]
    rising = [m.start() + 1 + start for m in re.finditer(rb"\x00\x01", window)]
    values = [data[edge] for edge in rising]
    periods += [b - a for a, b in zip(rising, rising[1:])]
    changes = [m.start() + 1 + start for m in re.finditer(rb"(?=\x00\x01|\x01\x00)", data[start:end])]
    position = 0
    for change in changes:
        while position < len(rising) and rising[position] <= change:
            position += 1
        if 0 < position < len(rising):
            holds.append(change - rising[position - 1])
            setups.append(rising[position] - change)
    frame = bytes(int("".join(map(str, values[i:i + 8])), 2) for i in range(0, len(values) - 7, 8))
    seen[(len(values), frame.hex(" ", 4))] += 1
print(f"clock period {min(periods) * NS:.0f}-{max(periods) * NS:.0f} ns, typical {collections.Counter(periods).most_common(1)[0][0] * NS:.0f} ns")
common = [p for p in periods if p * NS < 3000]
print(f"average period {sum(common) / len(common) * NS:.1f} ns = {1e6 / (sum(common) / len(common) * NS):.1f} kHz, longer pauses {len(periods) - len(common)}")
print(f"data set up {min(setups) * NS:.0f} ns or more before the rising edge, held {min(holds) * NS:.0f} ns or more after it")
for (count, frame), times in list(seen.items())[:12]:
    print(times, "x", count, "bits:", frame)
