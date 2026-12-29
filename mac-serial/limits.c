// Measures: the longest wait for write space at each baud rate, whether
// tcdrain waits for the data, how fast the adapter really sends, and whether
// the tty.* name opens
#include <IOKit/serial/ioss.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
int main(int c, char** v) {
  int fd = open(v[1], O_RDWR|O_NOCTTY|O_NONBLOCK|O_CLOEXEC); if (fd < 0) { perror("open"); return 1; }
  struct termios t; tcgetattr(fd, &t); cfmakeraw(&t); t.c_cflag |= CREAD|CLOCAL; cfsetspeed(&t, 9600);
  if (tcsetattr(fd, TCSANOW, &t)) { perror("tcsetattr"); }
  int rts = TIOCM_RTS, dtr = TIOCM_DTR; ioctl(fd, TIOCMBIC, &rts); ioctl(fd, TIOCMBIS, &dtr); // hold the chip in reset
  static char data[200000];
  struct { speed_t rate; size_t size; } runs[] = {{1200,600},{1200,8000},{9600,20000},{115200,60000},{2000000,200000},{3,5}};
  for (int i = 0; i < 6; i++) {
    speed_t s = runs[i].rate; int r = ioctl(fd, IOSSIOSPEED, &s);
    double start = now(), longest = 0; size_t left = runs[i].size; int waits = 0;
    while (left) {
      ssize_t n = write(fd, data, left);
      if (n > 0) { left -= n; continue; }
      if (errno != EAGAIN) { perror("write"); break; }
      fd_set w; FD_ZERO(&w); FD_SET(fd, &w); struct timeval limit = {20, 0};
      double a = now(); int q = select(fd+1, 0, &w, 0, &limit); double d = now() - a; waits++;
      if (d > longest) { longest = d; }
      if (q == 0) { puts("20 s limit"); break; }
    }
    double wrote = now() - start; tcdrain(fd); double drained = now() - start;
    printf("%8lu baud ioctl=%d %7zu bytes: write %.3f s, drained %.3f s, expected %.3f s, longest wait %.3f s in %d waits\n",
      runs[i].rate, r, runs[i].size, wrote, drained, runs[i].size * 10.0 / runs[i].rate, longest, waits);
    fflush(stdout);
  }
  tcflush(fd, TCIOFLUSH); close(fd);
}
