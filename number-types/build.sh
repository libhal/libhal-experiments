#!/bin/zsh
# Builds every benchmark image into out/.
set -eu
cd ${0:A:h}
BIN=${LLVM_ROOT:?}/bin
mkdir -p out
common=(-Os -g -std=c++23 -ffunction-sections -fdata-sections -fno-exceptions -fno-rtti -Wall -Wextra)
build() {
  local name=$1 ld=$2; shift 2
  $BIN/clang++ "$@" $common -c bench.cpp -o out/$name.bench.o
  $BIN/clang++ "$@" $common -c startup.cpp -o out/$name.startup.o
  $BIN/clang++ "$@" -fuse-ld=lld -nostartfiles -Wl,--gc-sections -L. -T$ld \
    out/$name.startup.o out/$name.bench.o -o out/$name.elf
}
m3=(-target armv7m-none-eabi -mcpu=cortex-m3 -mfloat-abi=soft)
m0=(-target armv6m-none-eabi -mcpu=cortex-m0 -mfloat-abi=soft)
m4f=(-target armv7em-none-eabi -mcpu=cortex-m4 -mfloat-abi=hard -mfpu=fpv4-sp-d16)
build qemu_m3 link_stm32.ld $m3
build qemu_m0 link_microbit.ld $m0
build qemu_m4f link_stm32.ld $m4f
build hw_m3_8mhz link_stm32.ld $m3 -DBENCH_DWT -DBENCH_CLOCK_MHZ=8
build hw_m3_72mhz link_stm32.ld $m3 -DBENCH_DWT -DBENCH_CLOCK_MHZ=72
$BIN/llvm-size out/*.elf
