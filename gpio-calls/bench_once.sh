#!/bin/zsh
# Build, check, flash and read the GPIO benchmark
cd ${WORK:?}
conan build bb-demos -pr:a hal/tc/llvm-23 -pr hal/mcu/stm32f103c8 -pr util-latest.profile 2>&1 | grep -E " error" | head
S=bb-demos/build/stm32f103c8-clang-23/MinSizeRel/gpio_bench.demangled.S
echo "run<> helpers: $(grep -c -E '^[0-9a-f]+ <unsigned int \(anonymous namespace\)::run<' $S)"
grep -A40 -E "^[0-9a-f]+ <.*copy_level_call" $S | grep -m3 -E "str|bx" | cut -c1-80
grep -E "bl\s.*copy_level_call" $S | head -2 | cut -c1-90
BIN=bb-demos/build/stm32f103c8-clang-23/MinSizeRel/gpio_bench.bin
for i in 1 2 3; do stm32loader -e -w -v -B -n -p ${BOARD_PORT:?} $BIN > flash.log 2>&1 && { echo "flashed on try $i"; break; }; tail -2 flash.log; done
python3 read_console.py
