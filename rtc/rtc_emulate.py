import sys
from unicorn import *
from unicorn.arm_const import *
from elftools.elf.elffile import ELFFile

class Chip:
    """The STM32F1 registers configure_clocks() uses, per RM0008."""
    def __init__(s, reset_needs_unlock):
        s.bdcr = 0; s.wipes = 0; s.ignored = 0
        s.reset_needs_unlock = reset_needs_unlock
        s.reset()
    def reset(s):  # a chip reset keeps the backup domain
        s.rcc = {}; s.pwr = {}
    def read_rcc(s, uc, off, size, _):
        v = s.rcc.get(off, 0)
        if off == 0x00: v |= (v & (1 << 16)) << 1 | (v & (1 << 24)) << 1
        if off == 0x04: v = (v & ~0xC) | (v & 3) << 2
        if off == 0x20: v = s.bdcr            # LSERDY (bit 1) never sets
        return v
    def write_rcc(s, uc, off, size, v, _):
        assert size == 4
        if off != 0x20: s.rcc[off] = v; return
        unlocked = s.pwr.get(0, 0) >> 8 & 1
        if v >> 16 & 1 and (unlocked or not s.reset_needs_unlock):
            s.bdcr = 1 << 16; s.wipes += 1; return
        if s.bdcr >> 16 & 1 and not v >> 16 & 1: s.bdcr = 0
        if not unlocked:
            s.ignored += 1; return
        source = s.bdcr >> 8 & 3 or v >> 8 & 3  # locked once selected
        s.bdcr = (v & 0x8005) | source << 8
    def read_pwr(s, uc, off, size, _): return s.pwr.get(off, 0)
    def write_pwr(s, uc, off, size, v, _):
        if s.rcc.get(0x1C, 0) >> 28 & 1: s.pwr[off] = v
    def state(s):
        b = s.bdcr
        src = ["none", "crystal", "internal", "hse/128"][b >> 8 & 3]
        return (f"crystal={'on' if b & 1 else 'off'} source={src} "
                f"rtc={'on' if b >> 15 & 1 else 'off'} "
                f"internal_osc={'on' if s.rcc.get(0x24, 0) & 1 else 'off'} "
                f"unlocked={s.pwr.get(0, 0) >> 8 & 1} wipes={s.wipes} "
                f"ignored_writes={s.ignored}")

def run(path, chip, name):
    elf = ELFFile(open(path, "rb"))
    uc = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
    uc.mem_map(0x08000000, 0x20000); uc.mem_map(0x20000000, 0x5000)
    uc.mem_map(0x40022000, 0x1000)
    uc.mmio_map(0x40021000, 0x1000, chip.read_rcc, None, chip.write_rcc, None)
    uc.mmio_map(0x40007000, 0x1000, chip.read_pwr, None, chip.write_pwr, None)
    for seg in elf.iter_segments():
        if seg["p_type"] == "PT_LOAD" and seg["p_filesz"]:
            for a in {seg["p_vaddr"], seg["p_paddr"]}: uc.mem_write(a, seg.data())
    sym = elf.get_section_by_name(".symtab").get_symbol_by_name(name)[0]
    uc.reg_write(UC_ARM_REG_SP, 0x20005000)
    uc.reg_write(UC_ARM_REG_LR, 0x0801FFF1)
    uc.emu_start(sym["st_value"] | 1, 0x0801FFF0, count=200000)
    returned = uc.reg_read(UC_ARM_REG_PC) & ~1 == 0x0801FFF0
    return "returned" if returned else "HUNG"

for path in sys.argv[1:]:
    for strict in (True, False):
        print(f"\n== {path.split('/')[-4]}  backup reset needs unlock: {strict}")
        for steps in (["case_defaults"], ["case_crystal"], ["case_internal"],
                      ["case_hse128"], ["case_crystal"] * 2,
                      ["case_internal", "case_crystal"],
                      ["case_crystal", "case_defaults"]):
            chip = Chip(strict)
            for i, step in enumerate(steps):
                if i: chip.reset()
                result = run(path, chip, step)
            print(f"{' -> reset -> '.join(x[5:] for x in steps):28} {result:9}{chip.state()}")
