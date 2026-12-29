#include <IOKit/serial/ioss.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>
static int fd;
static void show(char const* what, int result) {
  int e = errno; struct termios t; tcgetattr(fd, &t);
  printf("%-34s %-28s ispeed=%lu ospeed=%lu\n", what, result ? strerror(e) : "ok", t.c_ispeed, t.c_ospeed);
}
static void ioss(speed_t s) { char b[64]; snprintf(b, 64, "IOSSIOSPEED %lu", s); speed_t v = s; show(b, ioctl(fd, IOSSIOSPEED, &v)); }
static void set(void) { struct termios t; tcgetattr(fd, &t); cfmakeraw(&t); t.c_cflag |= CREAD|CLOCAL; show("tcsetattr as read", tcsetattr(fd, TCSADRAIN, &t)); }
static void set_std(speed_t s) { struct termios t; tcgetattr(fd, &t); cfsetspeed(&t, s); char b[64]; snprintf(b,64,"tcsetattr speed %lu", s); show(b, tcsetattr(fd, TCSADRAIN, &t)); }
int main(int c, char** v) {
  fd = open(v[1], O_RDWR|O_NOCTTY|O_NONBLOCK|O_CLOEXEC); if (fd < 0) { perror("open"); return 1; }
  show("open", 0);
  ioss(2000000); set(); ioss(2000000);
  puts("-- 3 Hz"); ioss(3); set(); ioss(2000000); set(); ioss(2000000);
  puts("-- recover"); set_std(9600); ioss(2000000); set(); ioss(2000000);
  puts("-- 50 MHz"); ioss(50000000); set(); ioss(2000000); set(); ioss(2000000);
  puts("-- recover"); set_std(9600); ioss(2000000); set(); ioss(2000000);
  puts("-- always 9600 in termios after bad"); ioss(50000000); set_std(9600); ioss(2000000);
  close(fd);
}
