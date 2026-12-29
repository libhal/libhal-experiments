# Virtual functions or templates

`driver-only/` measures the driver without the rest of the program,
`always-inline/` tests whether `always_inline` helps, `real/` checks libhal's
own output pin, and `godbolt-sensor/` makes the Compiler Explorer version.

## Results

2026-12-28, LLVM 23, Cortex-M3, `-Os`, link-time optimization on. Compiled
only, not run on a board. Whole program, for a small model of an IMU driver:

| Program | Virtual functions | Template |
| --- | --- | --- |
| One sensor | 1,148 B | 1,096 B |
| Two sensors on two bus types | 1,722 B | 2,184 B |

A call through libhal's public functions still uses the vtable, even when the
driver's type is `final` and known.
