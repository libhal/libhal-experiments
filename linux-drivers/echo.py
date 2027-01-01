import os,sys,termios,tty,select,time
fd=os.open(sys.argv[1],os.O_RDWR|os.O_NOCTTY|os.O_NONBLOCK); tty.setraw(fd)
a=termios.tcgetattr(fd); a[4]=a[5]=termios.B2000000; termios.tcsetattr(fd,termios.TCSANOW,a)
for size in (256,4000,40000):
    data=bytes(((i*7)^(i>>8))&255 for i in range(size)); sent=0; got=b''; end=time.time()+4
    while time.time()<end and len(got)<size:
        r,w,_=select.select([fd],[fd] if sent<size else [],[],.2)
        if r: got+=os.read(fd,65536)
        if w: sent+=os.write(fd,data[sent:])
    bad=next((i for i,(x,y) in enumerate(zip(got,data)) if x!=y),None)
    print(f"python: {size} sent {sent} got {len(got)} first wrong {bad}",flush=True)
