#!/usr/bin/env python3
"""Prints each workload's own flash size and the library routines it calls
(transitively), with their sizes, for each image. JSON output."""
import json, re, subprocess, os
HERE = os.path.dirname(os.path.abspath(__file__))
BIN = os.environ["LLVM_ROOT"] + "/bin"
IMAGES = ["qemu_m3", "qemu_m0", "qemu_m4f"]
src = open(os.path.join(HERE, "bench.cpp")).read()
pairs = re.findall(r'workload\{ "([^"]+)", (\w+) \}', src)

def run(*a):
    return subprocess.run(a, capture_output=True, text=True).stdout

out = {}
for image in IMAGES:
    elf = f"{HERE}/out/{image}.elf"
    sizes = {}
    for line in run(f"{BIN}/llvm-nm", "-C", "-S", "--defined-only", elf).splitlines():
        p = line.split()
        if len(p) >= 4 and p[2] in "tTwW":
            sizes[" ".join(p[3:])] = int(p[1], 16)
    dis = run(f"{BIN}/llvm-objdump", "-d", "-C", "--no-show-raw-insn", elf)
    calls, cur = {}, None
    for line in dis.splitlines():
        m = re.match(r"^[0-9a-f]+ <(.+)>:$", line)
        if m:
            cur = m.group(1); calls.setdefault(cur, set()); continue
        m = re.search(r"\bb(?:l|lx|\.w|)\s+0x[0-9a-f]+ <(.+?)(?:\+0x[0-9a-f]+)?>", line)
        if cur and m and m.group(1) != cur:
            calls[cur].add(m.group(1))
    res = {}
    for name, fn in pairs[1:]:
        fn = fn + "()"
        seen, todo = set(), list(calls.get(fn, ()))
        while todo:
            f = todo.pop()
            if f in seen or f == fn: continue
            seen.add(f); todo += list(calls.get(f, ()))
        res[name] = {"own": sizes.get(fn, 0),
                     "library": {f: sizes.get(f, 0) for f in sorted(seen)}}
    out[image] = res
print(json.dumps(out, indent=1))
