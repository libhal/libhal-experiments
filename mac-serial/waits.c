#include <IOKit/serial/ioss.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
int main(int c, char** v) {
  int fd = open(v[1], O_RDWR|O_NOCTTY|O_NONBLOCK|O_CLOEXEC); if (fd < 0) { perror("open"); return 1; }
  struct termios t; tcgetattr(fd, &t);
  printf("fresh c_cflag: CSTOPB=%d PARENB=%d\n", !!(t.c_cflag & CSTOPB), !!(t.c_cflag & PARENB));
  cfmakeraw(&t); t.c_cflag |= CREAD|CLOCAL; t.c_cflag &= ~(CSTOPB|PARENB); cfsetspeed(&t, 9600); tcsetattr(fd, TCSANOW, &t);
  int rts = TIOCM_RTS, dtr = TIOCM_DTR; ioctl(fd, TIOCMBIC, &rts); ioctl(fd, TIOCMBIS, &dtr);
  static char data[8000000];
  struct { speed_t rate; double seconds; } runs[] = {{300,25},{1200,15},{9600,8},{115200,5},{2000000,5}};
  for (int i = 0; i < 5; i++) {
    speed_t s = runs[i].rate; int r = ioctl(fd, IOSSIOSPEED, &s);
    double start = now(), longest = 0; size_t total = 0, first = 0; int waits = 0;
    while (now() - start < runs[i].seconds && total < sizeof(data)) {
      ssize_t n = write(fd, data, sizeof(data) - total);
      if (n > 0) { total += n; continue; }
      if (errno != EAGAIN) { perror("write"); break; }
      if (!first) { first = total; }
      fd_set w; FD_ZERO(&w); FD_SET(fd, &w); struct timeval limit = {30, 0};
      double a = now(); select(fd+1, 0, &w, 0, &limit); double d = now() - a; waits++;
      if (d > longest) { longest = d; }
    }
    double e = now() - start;
    printf("%8lu baud: ioctl=%d, macOS buffered about %zu bytes at once, longest wait %.4f s in %d waits, %.0f bytes/s after that\n",
      runs[i].rate, r, first, longest, waits, (total - first) / e);
    fflush(stdout);
    tcflush(fd, TCOFLUSH);
  }
  close(fd);
}
