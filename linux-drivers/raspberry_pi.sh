#!/bin/sh
# Boots an emulated Raspberry Pi 3 with an EEPROM (0x50) and a temperature
# sensor (0x48) on its I2C bus. See the README for the three files it needs.
# usage: raspberry_pi.sh <folder with Image, pi.dtb and initrd.gz>
cd "$1" || exit 1
exec qemu-system-aarch64 -M raspi3b -kernel Image -dtb pi.dtb \
  -initrd initrd.gz -no-reboot -nographic \
  -append "console=ttyAMA1,115200 console=ttyS1,115200 rdinit=/init quiet" \
  -device at24c-eeprom,bus=i2c-bus.1,address=0x50,rom-size=256,address-size=1 \
  -device tmp105,bus=i2c-bus.1,address=0x48
