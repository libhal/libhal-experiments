#!/usr/bin/env python3
"""Runs each QEMU image with the instruction counting plugin and prints the
instructions each workload executed, minus the empty baseline.

Usage: run_qemu.py  (prints JSON: {image: {workload: instructions}})
"""
import json, re, subprocess, sys, time, os

HERE = os.path.dirname(os.path.abspath(__file__))
NM = os.environ["LLVM_ROOT"] + "/bin/llvm-nm"
MACHINES = {f"qemu_{core}_{opt}": machine for opt in ("Os", "O2") for core, machine in (("m3", "netduino2"), ("m0", "microbit"))}

def names():
    src = open(os.path.join(HERE, "bench.cpp")).read()
    return re.findall(r'workload\{ "([^"]+)"', src)

def symbol(elf, name):
    out = subprocess.run([NM, elf], capture_output=True, text=True).stdout
    for line in out.splitlines():
        parts = line.split()
        if parts[-1] == name:
            return int(parts[0], 16)
    raise SystemExit(f"no {name} in {elf}")

results = {}
for image, machine in MACHINES.items():
    elf = os.path.join(HERE, "out", image + ".elf")
    start, stop = symbol(elf, "mark_start"), symbol(elf, "mark_stop")
    plugin = f"{HERE}/insn_window.dylib,start={start:#x},stop={stop:#x}"
    proc = subprocess.Popen(
        ["qemu-system-arm", "-M", machine, "-nographic", "-monitor", "none",
         "-serial", "none", "-semihosting-config", "enable=on,target=native",
         "-kernel", elf, "-plugin", plugin, "-d", "plugin"],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    try:
        out, _ = proc.communicate(timeout=60)
    except subprocess.TimeoutExpired:
        proc.kill()
        out, _ = proc.communicate()
    counts = [int(m) for m in re.findall(r"^window \d+ (\d+)$", out, re.M)]
    workloads = names()
    if len(counts) != len(workloads) or "bench: done" not in out:
        sys.exit(f"{image}: got {len(counts)} windows\n{out[-2000:]}")
    base = counts[0]
    results[image] = {w: c - base for w, c in zip(workloads[1:], counts[1:])}
print(json.dumps(results, indent=1))
