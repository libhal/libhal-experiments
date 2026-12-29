"""Measures bit-bang I2C and SPI timing from a sigrok VCD capture."""
import sys, re, statistics as st

def load(path):
    ids, edges, t, level = {}, {}, 0.0, {}
    for line in open(path):
        m = re.match(r"\$var wire 1 (\S+) (\S+) \$end", line)
        if m:
            ids[m.group(1)] = m.group(2); edges[m.group(2)] = []; continue
        for tok in line.split():
            if tok.startswith("#"):
                t = int(tok[1:]) / 1e4  # microseconds
            elif tok[0] in "01" and tok[1:] in ids:
                ch, v = ids[tok[1:]], int(tok[0])
                if ch in level and level[ch] != v:
                    edges[ch].append((t, v))
                level[ch] = v
    return edges

def level_at(edges, t, initial=1):
    v = initial
    for et, ev in edges:
        if et > t: break
        v = ev
    return v

e = load(sys.argv[1])
scl, sda = e["D2"], e["D3"]
sck, copi, cs = e["D10"], e["D11"], e["D13"]

# ---- I2C: split at start conditions (SDA falls while SCL is high)
starts = [t for t, v in sda if v == 0 and level_at(scl, t) == 1]
stops = [t for t, v in sda if v == 1 and level_at(scl, t) == 1]
print("I2C transactions:", len(starts))
for i, s in enumerate(starts):
    end = next(x for x in stops if x > s)
    ev = [(t, v) for t, v in scl if s < t <= end]
    lows = [ev[k + 1][0] - ev[k][0] for k in range(len(ev) - 1) if ev[k][1] == 0]
    highs = [ev[k + 1][0] - ev[k][0] for k in range(len(ev) - 1) if ev[k][1] == 1]
    rises = [t for t, v in ev if v == 1]
    periods = [rises[k + 1] - rises[k] for k in range(len(rises) - 1)]
    first_fall = ev[0][0]
    last_rise = rises[-1]
    # Data setup: each SDA change between SCL edges, to the next SCL rise
    setups, holds = [], []
    for t, v in sda:
        if s < t < end and level_at(scl, t) == 0:
            nr = next((r for r in rises if r > t), None)
            pf = max((f for f, fv in ev if fv == 0 and f < t), default=None)
            if nr: setups.append(nr - t)
            if pf: holds.append(t - pf)
    if i < 4:
        print(f" #{i}: SCL period {st.median(periods):.2f} us ({1000/st.median(periods):.0f} kHz), "
              f"low min {min(lows):.2f} us, high min {min(highs):.2f} us, "
              f"start hold (SDA fall->SCL fall) {first_fall - s:.2f} us, "
              f"stop setup (SCL rise->SDA rise) {end - last_rise:.2f} us, "
              f"data setup min {min(setups):.2f} us, data hold min {min(holds):.2f} us, "
              f"clocks {len(rises)}")
gaps = [starts[k + 1] - next(x for x in stops if x > starts[k]) for k in range(len(starts) - 1)]
print(f" bus free between stop and next start, min {min(gaps):.1f} us")

# ---- SPI: CS low to CS high
falls = [t for t, v in cs if v == 0]
print("SPI transfers:", len(falls))
for i, f in enumerate(falls[:4]):
    r = next(t for t, v in cs if v == 1 and t > f)
    ev = [(t, v) for t, v in sck if f < t < r]
    idle = level_at(sck, f + 0.01)
    rises = [t for t, v in ev if v == 1]
    periods = [rises[k + 1] - rises[k] for k in range(len(rises) - 1)]
    lead = ev[0][1]  # level after the first (leading) edge
    lead_edges = [t for t, v in ev if v == lead]
    trail_edges = [t for t, v in ev if v != lead]
    changes = [t for t, v in copi if f < t < r]
    # Where does COPI change relative to SCK? Classify each change by the
    # nearest preceding SCK edge.
    after_lead = sum(1 for c in changes if max([x for x in lead_edges if x <= c], default=-1) >
                     max([x for x in trail_edges if x <= c], default=-1))
    setup = min(min(x for x in (lead_edges if idle == 0 or True else []) if x > c) - c
                for c in changes if any(x > c for x in lead_edges))
    print(f" #{i}: SCK idle {idle} (CPOL={idle}), {len(rises)} rising edges, "
          f"period {st.median(periods):.2f} us ({1000/st.median(periods):.0f} kHz), "
          f"CS low to first edge {ev[0][0] - f:.2f} us, last edge to CS high {r - ev[-1][0]:.2f} us, "
          f"COPI changes: {len(changes)}, {after_lead} right after a leading edge "
          f"(CPHA={'1' if after_lead == len(changes) else '0' if after_lead == 0 else '?'}), "
          f"min COPI setup before a leading edge {setup:.2f} us")
