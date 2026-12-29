#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <termios.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <IOKit/serial/ioss.h>
int main(void){
  int m=posix_openpt(O_RDWR|O_NOCTTY); grantpt(m); unlockpt(m); char*n=ptsname(m); printf("%s\n",n);
  int s=open(n,O_RDWR|O_NOCTTY|O_NONBLOCK); printf("open %d\n",s);
  printf("excl %d %s\n",ioctl(s,TIOCEXCL),strerror(errno));
  int s2=open(n,O_RDWR|O_NOCTTY|O_NONBLOCK); printf("second open %d %s\n",s2,s2<0?strerror(errno):"");
  struct termios t; tcgetattr(s,&t); cfmakeraw(&t); printf("setattr %d\n",tcsetattr(s,TCSADRAIN,&t));
  speed_t b=2000000; errno=0; printf("speed %d errno %d %s\n",ioctl(s,IOSSIOSPEED,&b),errno,strerror(errno));
  int d=TIOCM_DTR; errno=0; printf("dtr %d errno %d %s\n",ioctl(s,TIOCMBIC,&d),errno,strerror(errno));
  int st=0; errno=0; printf("get %d errno %d st %x\n",ioctl(s,TIOCMGET,&st),errno,st);
  char buf[4096]; memset(buf,'a',sizeof buf); long tot=0; for(;;){ ssize_t r=write(s,buf,sizeof buf); if(r<0){printf("full after %ld: %s\n",tot,strerror(errno));break;} tot+=r;}
  fd_set w; FD_ZERO(&w); FD_SET(s,&w); struct timeval tv={0,100000}; printf("select w %d\n",select(s+1,0,&w,0,&tv));
  close(m);
  errno=0; ssize_t r=write(s,buf,1); printf("write after master close %zd %s\n",r,strerror(errno));
  errno=0; r=read(s,buf,1); printf("read after master close %zd %s\n",r,strerror(errno));
  int f=open("/etc/hosts",O_RDONLY|O_NONBLOCK); printf("isatty file %d %s\n",isatty(f),strerror(errno));
  int z=open("/dev/cu.nothing",O_RDWR); printf("%d %s\n",z,strerror(errno));
  return 0;}
