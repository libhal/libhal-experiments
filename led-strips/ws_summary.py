"""Group decoded updates by the color of their first LED: ws_summary.py <raw> <demo|stress>"""
import collections
import re
import sys

NS = 1000 / 12
words = open(sys.argv[1], "rb").read()
bits = words[1::2].translate(bytes(value >> 3 & 1 for value in range(256)))  # D11
runs = [(m.start(), m.end() - m.start(), bits[m.start()]) for m in re.finditer(rb"\x00+|\x01+", bits)]
updates, current = [], []
for index in range(1, len(runs) - 1):
    start, length, level = runs[index]
    if level:
        low = runs[index + 1][1]
        current.append((length * NS, low * NS, start))
        # 1 ms, so the pieces of an update that was split stay together
        if low * NS > 1_000_000:
            updates.append(current)
            current = []
groups = collections.defaultdict(list)
for update in updates[1:]:  # the first may have started before the capture
    value = 0
    for high, _, _ in update[:24]:
        value = value * 2 + (high >= 480)
    groups[(value >> 8 & 255, value >> 16, value & 255)].append(update)
expected = [((i * 4 + 1) & 255, 255 - i, i ^ 0x5A) for i in range(60)]
for first, members in groups.items():
    highs = [high for update in members for high, _, _ in update]
    zeros = [high for high in highs if high < 480]
    ones = [high for high in highs if high >= 480]
    lows = [low for update in members for _, low, _ in update[:-1]]
    sizes = collections.Counter(len(update) for update in members)
    wrong = 0
    shown = None
    for update in members:
        data = []
        for p in range(0, len(update) - 7, 8):
            value = 0
            for high, _, _ in update[p:p + 8]:
                value = value * 2 + (high >= 480)
            data.append(value)
        leds = [(data[i + 1], data[i], data[i + 2]) for i in range(0, len(data) - 2, 3)]
        shown = leds
        if sys.argv[2] == "stress":
            wrong += leds[1:] != expected[1:]
    print(f"first LED {first}: {len(members)} updates, pulses per update {dict(sizes)}, updates with wrong data {wrong}")
    print(f"   0 high {min(zeros):.0f}-{max(zeros):.0f} avg {sum(zeros) / len(zeros):.1f} ns | 1 high {min(ones):.0f}-{max(ones):.0f} avg {sum(ones) / len(ones):.1f} ns"
          f" | low {min(lows):.0f}-{max(lows):.0f} ns | lows over 5 us: {sum(low > 5000 for low in lows)}")
    if sys.argv[2] == "demo":
        print("   ", shown)
