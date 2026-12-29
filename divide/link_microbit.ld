/* nRF51822 on QEMU's microbit: Cortex-M0, flash at 0, 16 KB RAM */
MEMORY
{
  FLASH (rx) : ORIGIN = 0x00000000, LENGTH = 256K
  RAM (rwx) : ORIGIN = 0x20000000, LENGTH = 16K
}
INCLUDE sections.ld
