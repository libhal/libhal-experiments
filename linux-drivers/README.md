# libhal-linux's drivers without a board

Checks libhal-linux's v2 drivers against Linux's real drivers, with simulated
hardware. To build one, add it to `TEST_NAMES` in libhal-linux's
`v2/CMakeLists.txt` and copy it to `v2/tests/<name>.test.cpp`. Without
arguments, a check does nothing.

Results from 2026-12-31, LLVM 23, QEMU 10.0.2, Ubuntu 24.04 ARM64:

| Check | Hardware | Result |
| --- | --- | --- |
| `pin.cpp` | `gpio-sim`, kernel 6.8.0-155-generic | all 33 checks pass |
| `serial.cpp` | FTDI adapter (QEMU's `usb-serial`) | passes, see below |
| `i2c.cpp` | Raspberry Pi 3 (QEMU's `raspi3b`), kernel 6.8.0-1068-raspi | 1 check fails, see below |

## Pins

`sudo ./gpio_sim.sh <program>`

## Serial

Run `echo_server.py` on the host, and give the virtual machine the adapter:

```
-device qemu-xhci,id=usb
-chardev socket,id=s0,host=127.0.0.1,port=5599
-device usb-serial,id=ftdi,chardev=s0,bus=usb.0
```

When the program prints `UNPLUG NOW`, enter `device_del ftdi` in QEMU's monitor.

- 300 to 3,000,000 baud are accepted, and 50,000,000 is refused. All parity
  settings are accepted. QEMU doesn't slow data down to the baud rate.
- The emulated adapter loses data in bursts of 40,000 bytes. `echo.py` shows the
  same without libhal: 13,408 bytes came back.

## I2C

`raspberry_pi.sh` needs Ubuntu's `linux-image-*-raspi` (unpacked with `zcat`),
`bcm2710-rpi-3-b.dtb` from `linux-modules-*-raspi` with the `i2c1` node's
`status` set to `okay`, and an initrd. The initrd's `/init` loads
`i2c-bcm2835.ko` and runs the check with `/dev/i2c-1`.

The check that fails is a write-then-read from a missing device. It succeeds and
returns `0xFF`, and so does `i2ctransfer -y 1 w1@0x20 0 r1`. Not known: whether
that comes from QEMU or from Linux's driver. Try it on a real board.
