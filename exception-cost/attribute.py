"""Sum a plugin PC histogram by function. Usage: attribute.py <elf> <plugin output>"""
import os
import bisect, subprocess, sys
NM = os.environ["GCC_ROOT"] + "/bin/arm-none-eabi-nm"
syms = []
for line in subprocess.run([NM, "-S", "-C", "--defined-only", sys.argv[1]], capture_output=True, text=True).stdout.splitlines():
    parts = line.split(None, 3)
    if len(parts) == 4 and parts[2] in "tTwW":
        syms.append((int(parts[0], 16) & ~1, int(parts[1], 16), parts[3]))
syms.sort()
starts = [s[0] for s in syms]
totals = {}
for line in open(sys.argv[2]):
    if line.startswith("pc "):
        _, pc, n = line.split(); pc = int(pc, 16); n = int(n)
        i = bisect.bisect_right(starts, pc) - 1
        name = syms[i][2] if i >= 0 and pc < syms[i][0] + syms[i][1] else hex(pc)
        name = name.split("(")[0]
        totals[name] = totals.get(name, 0) + n
for name, n in sorted(totals.items(), key=lambda x: -x[1]):
    print(f"{n:6d}  {name}")
