#!/bin/zsh
# Build the benchmark against one libexcept source tree with GCC 14.3, using
# libexcept's package link flags (258d305).
# Usage: build.sh <libexcept source root> <out elf> [extra -D flags...]
set -eu
cd ${0:A:h}
GXX=${GCC_ROOT:?}/bin/arm-none-eabi-g++
SRC=$1; OUT=$2; shift 2
INC=(-I$SRC/include -isystem $CONAN_PACKAGES/libha3a45e75f302bf/p/include -isystem $CONAN_PACKAGES/libha4479b0f5b29c2/p/include -isystem $CONAN_PACKAGES/tl-fu31454aa876889/p/include)
CPU=(-mcpu=cortex-m3 -mthumb -mfloat-abi=soft)
D=${OUT:r}.d; mkdir -p $D
for f in exception libunwind_wrappers; do
  $GXX $CPU -Os -ffunction-sections -fdata-sections -std=c++23 -g -fexceptions -fno-rtti $INC -c $SRC/runtime/armv7/$f.cpp -o $D/$f.o
done
$GXX $CPU -Os -ffunction-sections -fdata-sections -std=c++23 -g -fexceptions "$@" -c bench.cpp -o $D/bench.o
$GXX $CPU -Os -std=c++23 -g -c startup.cpp -o $D/startup.o
$GXX $CPU -nostartfiles --specs=nano.specs --specs=nosys.specs -T link.ld -Wl,--gc-sections \
  -Wl,--wrap=__cxa_throw -Wl,--wrap=__cxa_rethrow -Wl,--wrap=__cxa_end_catch \
  -Wl,--wrap=__cxa_begin_catch -Wl,--wrap=__cxa_end_cleanup -Wl,--wrap=_Unwind_Resume \
  -Wl,--wrap=__cxa_allocate_exception -Wl,--wrap=__cxa_free_exception -Wl,--wrap=__cxa_call_unexpected \
  -Wl,--wrap=__gxx_personality_v0 -Wl,--wrap=__gcc_personality_v0 \
  -Wl,--wrap=__aeabi_unwind_cpp_pr0 -Wl,--wrap=__aeabi_unwind_cpp_pr1 -Wl,--wrap=__aeabi_unwind_cpp_pr2 \
  $D/startup.o $D/bench.o $D/exception.o $D/libunwind_wrappers.o -o $OUT 2>&1 | grep -v "is not implemented\|does not take linker garbage\|in function" || true
test -f $OUT
