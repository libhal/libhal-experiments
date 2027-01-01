#!/bin/sh
# Makes a simulated GPIO chip with 8 pins and runs the pin checks on it.
# usage: gpio_sim.sh <pin check program>. Needs root and the gpio-sim module.
set -e
modprobe gpio-sim
CONFIG=/sys/kernel/config/gpio-sim/test
mkdir -p $CONFIG/bank
echo 8 > $CONFIG/bank/num_lines
echo 1 > $CONFIG/live
CHIP=$(cat $CONFIG/bank/chip_name)
"$1" "/dev/$CHIP" "/sys/devices/platform/$(cat $CONFIG/dev_name)/$CHIP"
