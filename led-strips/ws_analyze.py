"""Decode a WS2812B signal from an analyzer capture: ws_analyze.py <raw file> <channel>"""
import re
import sys

RATE_MHZ = 12
NS = 1000 / RATE_MHZ
words = open(sys.argv[1], "rb").read()
channel = int(sys.argv[2])
raw = words[channel // 8::2]
mask = 1 << (channel % 8)
table = bytes(1 if value & mask else 0 for value in range(256))
bits = raw.translate(table)

# Runs of high and low samples
runs = [(match.start(), match.end() - match.start(), bits[match.start()]) for match in re.finditer(rb"\x00+|\x01+", bits)]
print("samples", len(bits), "runs", len(runs))

# An update ends when the line stays low for more than 50 us.
updates = []
current = []
for index, (start, length, level) in enumerate(runs[1:-1], start=1):
    if level == 1:
        current.append((length, runs[index + 1][1], start))
        if runs[index + 1][1] * NS > 50_000:
            updates.append(current)
            current = []

expected = [((i * 4 + 1) & 255, 255 - i, i ^ 0x5A) for i in range(60)]
for number, update in enumerate(updates):
    zeros = [high for high, _, _ in update if high * NS < 480]
    ones = [high for high, _, _ in update if high * NS >= 480]
    gaps = [low for _, low, _ in update[:-1]]
    data = []
    for position in range(0, len(update) - 7, 8):
        value = 0
        for high, _, _ in update[position:position + 8]:
            value = value * 2 + (high * NS >= 480)
        data.append(value)
    leds = [(data[i + 1], data[i], data[i + 2]) for i in range(0, len(data) - 2, 3)]
    wrong = ""
    if len(sys.argv) > 3:
        wrong = f"wrong LEDs {sum(a != b for a, b in zip(leds[1:], expected[1:]))}"
    zero_text = f"0: {min(zeros) * NS:.0f}-{max(zeros) * NS:.0f} avg {sum(zeros) / len(zeros) * NS:.0f}" if zeros else ""
    one_text = f"1: {min(ones) * NS:.0f}-{max(ones) * NS:.0f} avg {sum(ones) / len(ones) * NS:.0f}" if ones else ""
    length_us = (update[-1][2] - update[0][2]) * NS / 1000
    print(f"{number}: pulses {len(update)} LEDs {len(leds)} first {leds[0] if leds else None} | {zero_text} | {one_text} | "
          f"longest low inside {max(gaps) * NS if gaps else 0:.0f} ns | {length_us:.1f} us | low after {update[-1][1] * NS / 1000:.0f} us | {wrong}")
