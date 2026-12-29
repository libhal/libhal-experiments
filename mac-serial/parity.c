#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>
int main(int c, char** v) {
  int fd = open(v[1], O_RDWR|O_NOCTTY|O_NONBLOCK|O_CLOEXEC); if (fd < 0) { perror("open"); return 1; }
  int rts = TIOCM_RTS, dtr = TIOCM_DTR;
  char const* names[] = {"even", "odd", "none"};
  for (int k = 0; k < 3; k++) {
    struct termios t; tcgetattr(fd, &t); cfmakeraw(&t); cfsetspeed(&t, 115200);
    t.c_cflag |= CREAD|CLOCAL; t.c_cflag &= ~(CSTOPB|PARENB|PARODD);
    if (k < 2) { t.c_cflag |= PARENB; } if (k == 1) { t.c_cflag |= PARODD; }
    t.c_iflag |= INPCK|PARMRK; t.c_iflag &= ~IGNPAR;
    if (tcsetattr(fd, TCSANOW, &t)) { perror("tcsetattr"); }
    ioctl(fd, TIOCMBIS, &rts); ioctl(fd, TIOCMBIS, &dtr); usleep(100000); ioctl(fd, TIOCMBIC, &dtr); usleep(100000);
    tcflush(fd, TCIFLUSH);
    unsigned char sync = 0x7F, get[2] = {0, 0xFF}, in[256]; write(fd, &sync, 1); usleep(60000); write(fd, get, 2); usleep(60000);
    int n = read(fd, in, sizeof(in)); printf("%s (errors marked FF 00):", names[k]); for (int i = 0; i < n; i++) { printf(" %02X", in[i]); } puts("");
  }
  close(fd);
}
