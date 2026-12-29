/* STM32F103C8 (64 KB flash, 20 KB RAM). Also boots on QEMU's netduino2 and
   netduinoplus2, which have more of both at the same addresses. */
MEMORY
{
  FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 64K
  RAM (rwx) : ORIGIN = 0x20000000, LENGTH = 20K
}
INCLUDE sections.ld
