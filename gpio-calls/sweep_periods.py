"""Median SCL period per rate setting from an i2c_sweep capture (SCL on D10)."""
import os
import sys, statistics as st
exec(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'bb_timing.py')).read().split("e = load")[0])
scl = load(sys.argv[1])[sys.argv[2] if len(sys.argv) > 2 else 'D10']
rises = [t for t, v in scl if v == 1]
# Split into settings at gaps over 2 ms, and find a pass start after a gap over 100 ms
groups, cur, starts = [], [rises[0]], []
for a, b in zip(rises, rises[1:]):
    if b - a > 2000:
        groups.append(cur); cur = []
        if b - a > 100_000: starts.append(len(groups))
    cur.append(b)
groups.append(cur)
rates = [100, 130, 150, 170, 200, 400, 10000]
first = starts[0]
for rate, g in zip(rates, groups[first:first + len(rates)]):
    periods = [b - a for a, b in zip(g, g[1:]) if b - a < 30]
    print(f"{rate:>6} kHz setting: SCL period median {st.median(periods):.3f} us -> {1000/st.median(periods):.0f} kHz, {st.median(periods)*72:.0f} cycles ({len(periods)} periods)")
print("mean period across each write's clocks:")
for rate, g in zip(rates, groups[first:first + len(rates)]):
    writes, cur = [], [g[0]]
    for a, b in zip(g, g[1:]):
        if b - a > 30: writes.append(cur); cur = []
        cur.append(b)
    writes.append(cur)
    means = [(w[-1] - w[0]) / (len(w) - 1) for w in writes if len(w) > 2]
    print(f"{rate:>6} kHz setting: mean {st.mean(means):.3f} us over {len(means)} writes, {len(writes[0])} rises each")
