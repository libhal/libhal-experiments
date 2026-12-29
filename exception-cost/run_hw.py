"""Flash a benchmark ELF to the STM32F103C8 through pyocd, run it and print
its results as JSON.

Usage: python3 run_hw.py <elf> <results address>
"""
import os
import json
import logging
import sys
import time

from pyocd.core.helpers import ConnectHelper
from pyocd.flash.file_programmer import FileProgrammer

PROBE = os.environ["PROBE"]
TARGET = "stm32f103c8"
MAGIC = 0xBE9C0001
NAMES = ["plain_depth1", "plain_depth9", "cleanup_depth1", "cleanup_depth9"]

logging.disable(logging.WARNING)

elf, address = sys.argv[1], int(sys.argv[2], 0)
with ConnectHelper.session_with_chosen_probe(
        unique_id=PROBE, target_override=TARGET,
        options={"frequency": 4000000}) as session:
    target = session.board.target
    FileProgrammer(session).program(elf)
    target.reset_and_halt()
    # Clear the results so a stale run can't be mistaken for this one.
    target.write_memory_block32(address, [0] * 20)
    target.resume()
    deadline = time.time() + 10
    words = []
    while time.time() < deadline:
        time.sleep(0.5)
        words = target.read_memory_block32(address, 20)
        if words[0] == MAGIC or words[1] != 0:
            break
    target.halt()

if words[0] != MAGIC:
    print(json.dumps({"error": "no result", "fault": words[1]}))
    sys.exit(1)
out = {"reps": words[2], "core_clock": words[3]}
for i, name in enumerate(NAMES):
    first, low, high, total = words[4 + 4 * i: 8 + 4 * i]
    out[name] = {"first": first, "min": low, "max": high,
                 "mean": total / words[2]}
print(json.dumps(out))
