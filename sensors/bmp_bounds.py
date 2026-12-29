import random, itertools
LIM=2**63
mx=0
def c(v):
    global mx
    mx=max(mx,abs(v)); assert -LIM<=v<LIM, "overflow"
    return v
def drv(cal,ut,up,oss):
    ac1,ac2,ac3,ac4,ac5,ac6,b1,b2,mc,md=cal
    x1=c((ut-ac6)*ac5)>>15; d=x1+md
    if d==0: return None
    n=c(mc*2048); x2=abs(n)//abs(d)*(1 if (n<0)==(d<0) else -1); b5=c(x1+x2)
    t=(b5+8)>>4
    b6=b5-4000; s=c(b6*b6)>>12
    x3=(c(b2*s)>>11)+(c(ac2*b6)>>11); b3=c(c((ac1*4+x3)<<oss)+2)>>2
    x3=((c(ac3*b6)>>13)+(c(b1*s)>>16)+2)>>2
    b4=c(ac4*(x3+32768))>>15; b7=c((up-b3)*(50000>>oss)); c(b7*2)
    if b4<=0: return None
    n=b7*2; p=abs(n)//b4*(1 if n>=0 else -1)
    if p<0 or p>1000000: return None
    x=c(c((p>>8)**2)*3038)>>16; y=c(-7357*p)>>16
    return t,p+((x+y+3791)>>4)
def ref32(cal,ut,up,oss):
    ac1,ac2,ac3,ac4,ac5,ac6,b1,b2,mc,md=cal
    x1=((ut-ac6)*ac5)>>15; d=x1+md; n=mc*2048
    x2=abs(n)//abs(d)*(1 if (n<0)==(d<0) else -1); b5=x1+x2; b6=b5-4000
    s=(b6*b6)>>12; x3=((b2*s)>>11)+((ac2*b6)>>11); b3=(((ac1*4+x3)<<oss)+2)>>2
    x3=(((ac3*b6)>>13)+((b1*s)>>16)+2)>>2; b4=(ac4*((x3+32768)&0xffffffff))&0xffffffff; b4>>=15
    b7=(((up-b3)&0xffffffff)*(50000>>oss))&0xffffffff
    p=(b7*2)//b4 if b7<0x80000000 else (b7//b4)*2
    x=(((p>>8)**2)*3038)>>16; y=(-7357*p)>>16
    return (b5+8)>>4,p+((x+y+3791)>>4)
S=[-32768,-1,1,32767]; U=[1,32768,65534]
n=0
for cal in itertools.product(S,S,S,U,U,U,S,S,S,S):
    if random.random()>0.05: continue
    ac5,ac6,md=cal[4],cal[5],cal[9]
    uts={0,65535,32768}
    c0=ac6-md*32768//ac5
    uts|={u for u in range(c0-3,c0+4) if 0<=u<65536}
    for ut in uts:
        for oss in range(4):
            for up in (0,(1<<(16+oss))-1):
                drv(cal,ut,up,oss); n+=1
for _ in range(1500000):
    cal=[random.randint(-32768,32767) for _ in range(3)]+[random.randint(1,65534) for _ in range(3)]+[random.randint(-32768,32767) for _ in range(4)]
    o=random.randrange(4); drv(cal,random.randrange(65536),random.randrange(1<<(16+o)),o); n+=1
print("cases",n,"largest intermediate 2^%.2f"%__import__('math').log2(mx))
ex=(408,-72,-14383,32741,32757,23153,6190,4,-8711,2868)
same=diff=0
for ut in range(22900,38000,37):
    for o in range(4):
        for up in range(0,1<<(16+o),(1<<o)*61+1):
            a=drv(ex,ut,up,o)
            if a is None or not(-400<=a[0]<=850 and 30000<=a[1]<=110000): continue
            if a==ref32(ex,ut,up,o): same+=1
            else: diff+=1
print("in range: same",same,"different",diff)
