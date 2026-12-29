#!/bin/zsh
# Builds every benchmark image into out/, at -Os and -O2.
set -eu
cd ${0:A:h}
BIN=${LLVM_ROOT:?}/bin
mkdir -p out
build() {
  local name=$1 ld=$2 opt=$3; shift 3
  local common=($opt -g -std=c++23 -ffunction-sections -fdata-sections -fno-exceptions -fno-rtti -Wall -Wextra)
  $BIN/clang++ "$@" $common -c bench.cpp -o out/$name.bench.o
  $BIN/clang++ "$@" $common -c startup.cpp -o out/$name.startup.o
  $BIN/clang++ "$@" -fuse-ld=lld -nostartfiles -Wl,--gc-sections -L. -T$ld \
    out/$name.startup.o out/$name.bench.o -o out/$name.elf
}
m3=(-target armv7m-none-eabi -mcpu=cortex-m3 -mfloat-abi=soft)
m0=(-target armv6m-none-eabi -mcpu=cortex-m0 -mfloat-abi=soft)
for opt in Os O2; do
  build qemu_m3_$opt link_stm32.ld -$opt $m3
  build qemu_m0_$opt link_microbit.ld -$opt $m0
  build hw_m3_${opt}_8mhz link_stm32.ld -$opt $m3 -DBENCH_DWT -DBENCH_CLOCK_MHZ=8
  build hw_m3_${opt}_72mhz link_stm32.ld -$opt $m3 -DBENCH_DWT -DBENCH_CLOCK_MHZ=72
done
