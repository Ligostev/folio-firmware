import numpy as np
from art import *

def head_top(px):
    for y in range(N):
        if px[y,16]: return y
    return 0

BOOK=["..###...###..",
      ".#...#.#...#.",
      "#.....#.....#",
      "#.##..#..##.#",
      "#.....#.....#",
      "#.##..#..##.#",
      "#############"]
def book(px, ht):
    out=px.copy()
    h=len(BOOK); w=len(BOOK[0]); x0=16-w//2; y0=N-h-2
    for r,line in enumerate(BOOK):
        for c,ch in enumerate(line):
            out[y0+r,x0+c]=(ch=='#')
    # white margin around the book so it reads against the body outline
    return out

def cap(px, ht):
    out=px.copy()
    base=max(ht+1,5)            # cap sits on top of the head
    # clear area above head where cap goes
    out[base-5:base+1,9:24]=False
    # board (flat diamond-ish)
    for x in range(10,23): out[base-4,x]=True
    for x in range(9,24): out[base-3,x]=True
    # cap body
    for y in (base-2,base-1,base):
        out[y,12:21]=True
    out[base-1,13:20]=False if False else out[base-1,13:20]
    # tassel hanging on the right
    out[base-3:base+2,23]=True; out[base+2,22:25]=True
    return out

def wild(px, eyes, ht):
    out=px.copy()
    # messy tuft of hair on top
    t=max(ht,3)
    for (x0,y0,x1,y1) in [(14,t,12,t-3),(16,t,16,t-4),(18,t,20,t-3),(15,t,14,t-2),(17,t,18,t-2)]:
        n=max(abs(x1-x0),abs(y1-y0))
        for i in range(n+1):
            x=round(x0+(x1-x0)*i/n); y=round(y0+(y1-y0)*i/n)
            if 0<=y<N: out[y,x]=True
    # mischievous slanted brows
    if len(eyes)==2:
        (ax,ay,aw,ah),(bx,by,bw,bh)=eyes
        for i in range(aw+1):
            out[ay-3+i//2 if ay-3+i//2>=0 else 0, ax-1+i]=True
        for i in range(bw+1):
            out[by-3+i//2 if by-3+i//2>=0 else 0, bx+bw-i]=True

    return out

def build_all():
    base=build()
    sch=[];wld=[]
    for t,f in enumerate(PETS):
        b=f(True); a=f(False)
        st_s=[];st_w=[]
        for st,sp in ((2,b),(3,a),(4,a)):
            frames=base[t][st]
            ht=head_top(frames[0])
            st_s.append([book(fr,ht) for fr in frames])
            st_w.append([wild(fr,sp.eyes,ht) for fr in frames])
        sch.append(st_s); wld.append(st_w)
    return base,sch,wld

if __name__=='__main__':
    base,sch,wld=build_all()
    sc=4;pad=6;W=N*sc+2*pad
    img=Image.new('L',(5*W,9*W),255); d=ImageDraw.Draw(img)
    def put(a,col,row):
        for y in range(N):
            for x in range(N):
                if a[y,x]: X=col*W+pad+x*sc;Y=row*W+pad+y*sc; d.rectangle([X,Y,X+sc-1,Y+sc-1],fill=0)
    for t in range(5):
        for i in range(3):
            put(sch[t][i][0],t,i); put(base[t][2+i][0],t,3+i); put(wld[t][i][0],t,6+i)
    img.save('/tmp/variants.png')
