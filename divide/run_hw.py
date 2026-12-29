#!/usr/bin/env python3
"""Flashes out/hw_m3_<clock>.elf to the STM32F103 MicroMod through pyOCD, runs
it, and prints each workload's min/max cycles as JSON.

Usage: run_hw.py Os|O2 72|8
"""
import json, logging, re, subprocess, sys, time, os
from pyocd.core.helpers import ConnectHelper
from pyocd.flash.file_programmer import FileProgrammer

HERE = os.path.dirname(os.path.abspath(__file__))
NM = os.environ["LLVM_ROOT"] + "/bin/llvm-nm"
PROBE = os.environ["PROBE"]
logging.disable(logging.WARNING)

elf = f"{HERE}/out/hw_m3_{sys.argv[1]}_{sys.argv[2]}mhz.elf"
syms = {l.split()[-1]: int(l.split()[0], 16)
        for l in subprocess.run([NM, elf], capture_output=True, text=True).stdout.splitlines()
        if len(l.split()) == 3}
names = re.findall(r'workload\{ "([^"]+)"', open(f"{HERE}/bench.cpp").read())
with ConnectHelper.session_with_chosen_probe(
        unique_id=PROBE, target_override="stm32f103c8",
        options={"frequency": int(os.environ.get("SWD_HZ", "4000000")), "connect_mode": os.environ.get("CONNECT", "halt")}) as session:
    target = session.board.target
    FileProgrammer(session).program(elf)
    target.reset_and_halt()
    target.resume()
    deadline = time.time() + 20
    while time.time() < deadline:
        time.sleep(0.5)
        target.halt()
        done = target.read32(syms["bench_done"])
        target.resume()
        if done == 0xB0BACAFE:
            break
    target.halt()
    words = target.read_memory_block32(syms["bench_results"], 2 * len(names))
    target.write32(0xE000EDF0, 0xA05F0000)  # clear C_DEBUGEN
if done == 0xBAD0BAD0:
    sys.exit("results MISMATCH between the two divides")
if done != 0xB0BACAFE:
    sys.exit("benchmark did not finish")
base = words[0]
print(json.dumps({n: {"min": words[2 * i] - base, "max": words[2 * i + 1] - base}
                  for i, n in enumerate(names) if i > 0}, indent=1))
