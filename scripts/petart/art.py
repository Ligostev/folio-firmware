import numpy as np
from PIL import Image, ImageDraw
N=32
def canvas(): return Image.new('1',(N,N),0)
def m(img): return np.array(img,dtype=bool)
def erode(a):
    b=a.copy()
    b[1:,:]&=a[:-1,:]; b[:-1,:]&=a[1:,:]; b[:,1:]&=a[:,:-1]; b[:,:-1]&=a[:,1:]
    return b
class S:
    """Sprite: black pixels (True). Build from silhouette shapes -> outline, then features."""
    def __init__(s): s.px=np.zeros((N,N),bool); s.eyes=[]
    def body(s, draw_fn):
        img=canvas(); d=ImageDraw.Draw(img); draw_fn(d); a=m(img)
        s.px |= a & ~erode(a)          # outline
        s.px &= ~erode(a)              # clear interior (white) of this part
        s.px |= a & ~erode(a)
    def blob(s, draw_fn):             # solid black part
        img=canvas(); d=ImageDraw.Draw(img); draw_fn(d); s.px|=m(img)
    def white(s, draw_fn):
        img=canvas(); d=ImageDraw.Draw(img); draw_fn(d); s.px&=~m(img)
    def pix(s, pts, v=True):
        for x,y in pts:
            if 0<=x<N and 0<=y<N: s.px[y,x]=v
    def eye(s,x,y,w=3,h=3,hl=True):
        s.eyes.append((x,y,w,h))
        s.px[y:y+h,x:x+w]=True
        if hl and h>=3: s.px[y,x]=False
def ell(b): return lambda d: d.ellipse(b,fill=1)
def poly(p): return lambda d: d.polygon(p,fill=1)
def multi(*fs):
    def f(d):
        for g in fs: g(d)
    return f

def blink(sp):
    out=sp.px.copy()
    for x,y,w,h in sp.eyes:
        out[y:y+h,x:x+w]=False; out[y+h-1,x-1 if w<3 else x:x+w+1]=True
    return out
def glasses(sp):
    out=sp.px.copy()
    img=Image.fromarray(np.zeros((N,N),np.uint8)); d=ImageDraw.Draw(img)
    cs=[]
    r=3.5
    if len(sp.eyes)==2:
        dist=abs(sp.eyes[1][0]-sp.eyes[0][0])
        r=min(3.5,dist/2-0.5)
    for x,y,w,h in sp.eyes:
        cx=x+w/2-0.5; cy=y+h/2-0.5
        d.ellipse([cx-r,cy-r,cx+r,cy+r],outline=1); cs.append((cx,cy))
    if len(cs)==2:
        (ax,ay),(bx,by)=cs; d.line([ax+r,ay,bx-r,by],fill=1)
    g=np.array(img,bool)
    out|=g
    if r<3.5:
        # tight rings: shrink the eyes to 2x2 dots so the lenses read as lenses
        for x,y,w,h in sp.eyes:
            out[y:y+h,x:x+w]=False; out[y+1:y+h,x+1:x+w]=True
    return out
def shell(px):
    out=px.copy()
    top=22
    out[top+1:,7:25]=False
    zig=[(7,top),(9,top+2),(11,top),(13,top+2),(15,top),(17,top+2),(19,top),(21,top+2),(23,top),(24,top+1)]
    img=Image.fromarray(np.zeros((N,N),np.uint8)); d=ImageDraw.Draw(img)
    d.line(zig,fill=1)
    d.arc([6,top-9,25,31],0,180,fill=1)
    d.line([(6,top-1),(7,top)],fill=1); d.line([(25,top-1),(24,top+1)],fill=1)
    g=np.array(img,bool); out|=g
    # clear inside shell below zigzag
    return out

# ---------------- pets -----------------
def chicken(baby):
    s=S()
    if baby:
        s.body(ell([9,12,23,28]))
        s.blob(multi(ell([14,9,16,12]),ell([16,10,18,12])))
        s.eye(12,17,2,2,False); s.eye(19,17,2,2,False)
        s.blob(poly([(15,20),(17,20),(16,22)]))
        s.pix([(13,29),(13,30),(19,29),(19,30),(12,30),(14,30),(18,30),(20,30)])
    else:
        s.body(ell([6,7,26,28]))
        s.blob(poly([(12,8),(12,4),(14,2),(15,4),(16,1),(18,4),(19,3),(21,5),(21,8)]))
        s.eye(11,13); s.eye(19,13)
        s.blob(poly([(14,17),(18,17),(16,20)]))
        s.body(ell([4,15,9,22])); s.body(ell([23,15,28,22]))
        s.pix([(12,29),(12,30),(11,31),(13,31),(12,31),(20,29),(20,30),(19,31),(21,31),(20,31)])
    return s
def tail_shape(pts, w):
    """A thick smooth curve (Catmull-Rom through pts, width w) for S.body: drawn outlined like the body."""
    pts=np.array(pts,float); c=[]
    for i in range(len(pts)-1):
        p0=pts[max(i-1,0)];p1=pts[i];p2=pts[i+1];p3=pts[min(i+2,len(pts)-1)]
        for t in np.linspace(0,1,8,endpoint=False):
            c.append(0.5*((2*p1)+(-p0+p2)*t+(2*p0-5*p1+4*p2-p3)*t*t+(-p0+3*p1-3*p2+p3)*t*t*t))
    c.append(pts[-1])
    def f(d):
        for x,y in c: d.ellipse([x-w/2,y-w/2,x+w/2,y+w/2],fill=1)
    return f
def cat(baby, tail=True):
    s=S()
    if baby:
        if tail:  # drawn first so the body covers its root; no tail while sitting in the shell
            # Side-swept curled tail. A short hidden root meets the rump;
            # the visible silhouette rises in a rounded arc instead of a straight stem.
            s.body(poly([(19,28),(22,28),(25,27),(27,25),(30,22),(30,19),
                         (29,18),(27,18),(26,19),(28,20),(28,22),(25,24),
                         (23,26),(19,26)]))
        s.body(multi(ell([8,10,24,25]),poly([(9,15),(9,6),(15,11)]),poly([(23,15),(23,6),(17,11)])))
        s.body(ell([11,22,21,31]))
        s.blob(poly([(10,10),(10,8),(12,10)])); s.blob(poly([(22,10),(22,8),(20,10)]))
        s.eye(12,15); s.eye(18,15)
        s.pix([(15,19),(16,19),(15,20) if False else (16,20)])
        s.pix([(5,18),(6,18),(7,18),(5,20),(6,20),(25,18),(26,18),(27,18),(25,20),(26,20)])
    else:
        # A slightly broader side-swept curl for adult cats.
        s.body(poly([(21,28),(24,28),(27,27),(29,25),(30,22),(30,19),
                     (29,18),(27,18),(26,19),(28,20),(28,22),(27,24),
                     (25,26),(21,26)]))
        s.body(multi(ell([6,6,26,22]),poly([(7,12),(7,1),(14,7)]),poly([(25,12),(25,1),(18,7)])))
        s.body(ell([9,19,23,31]))
        s.blob(poly([(8,7),(8,3),(11,6)])); s.blob(poly([(24,7),(24,3),(21,6)]))
        s.eye(11,11); s.eye(19,11)
        s.blob(poly([(15,15),(17,15),(16,16)]))
        s.pix([(14,17),(15,18),(17,18),(18,17)])
        s.pix([(2,14),(3,14),(4,14),(5,14),(2,17),(3,16),(4,16),(5,16),(27,14),(28,14),(29,14),(30,14),(27,16),(28,16),(29,16),(30,17)])
        s.pix([(13,31),(14,31),(18,31),(19,31)])
    # Small, open-top U-shaped front paws on the lower belly.
    # Keep them as a few 1-bit pixels so they match the original sprite style.
    paw_pixels = [
        # Left and right mitten-like paws: stepped outer edge, soft diagonal toe end.
        (13,25),(13,26),(13,27),(14,28),(15,28),(15,27),
        (18,27),(18,28),(19,28),(20,27),(20,26),(20,25),
    ]
    s.pix(paw_pixels)
    if baby:
        # Give the kitten the same two tiny separated hind feet used on older cats.
        s.px[31, 14:18] = False
        s.pix([(13,31),(14,31),(18,31),(19,31)])
    return s
def dog(baby):
    s=S()
    if baby:
        s.body(ell([9,10,23,24])); s.body(ell([11,21,21,31]))
        s.blob(ell([6,11,11,21])); s.blob(ell([21,11,26,21]))
        s.white(ell([12,17,20,23])); s.body(ell([12,17,20,23]))
        s.eye(12,14,2,2,False); s.eye(18,14,2,2,False)
        s.blob(ell([15,18,17,19]))
        s.pix([(16,20),(15,21),(17,21)])
    else:
        s.body(ell([7,4,25,21])); s.body(ell([9,18,23,31]))
        s.blob(ell([3,6,9,19])); s.blob(ell([23,6,29,19]))
        s.white(ell([11,12,21,21])); s.body(ell([11,12,21,21]))
        s.eye(11,8); s.eye(19,8)
        s.blob(ell([14,13,18,16]))
        s.pix([(16,17),(16,18),(15,19),(17,19)])
        s.blob(lambda d: d.line([(24,27),(27,25),(28,22),(28,20)],fill=1,width=2))   # tail, outside the body
        s.blob(ell([9,28,13,31])); s.blob(ell([19,28,23,31]))
    return s
def dragon(baby):
    s=S()
    if baby:
        s.body(multi(poly([(8,16),(3,10),(5,19),(9,22)]),poly([(24,16),(29,10),(27,19),(23,22)])))
        s.body(ell([9,10,23,24])); s.body(ell([10,20,22,31]))
        s.blob(poly([(11,11),(12,8),(14,10)])); s.blob(poly([(21,11),(20,8),(18,10)]))
        s.eye(12,14,2,2,False); s.eye(18,14,2,2,False)
        s.pix([(15,19),(17,19)])
        for y in (24,26,28): s.pix([(x,y) for x in range(13,20)])
    else:
        s.body(multi(poly([(9,16),(1,4),(3,13),(0,15),(4,18),(9,22)]),poly([(23,16),(31,4),(29,13),(31,15),(28,18),(23,22)])))
        s.body(ell([8,4,24,20])); s.body(ell([8,16,24,31]))
        s.blob(poly([(10,6),(9,0),(13,4)])); s.blob(poly([(22,6),(23,0),(19,4)]))
        s.eye(11,9); s.eye(19,9)
        s.pix([(14,15),(18,15)])
        s.pix([(13,17),(14,18),(15,18),(16,18),(17,18),(18,18),(19,17)])
        for y in (21,24,27): s.pix([(x,y) for x in range(12,21)])
        s.pix([(16,0),(16,1),(15,2),(17,2)])
    return s
def bunny(baby):
    s=S()
    if baby:
        s.body(multi(ell([10,2,15,16]),ell([17,2,22,16])))
        s.body(ell([8,11,24,25])); s.body(ell([11,22,21,31]))
        s.blob(ell([12,5,13,12])); s.blob(ell([19,5,20,12]))
        s.eye(12,16,2,2,False); s.eye(18,16,2,2,False)
        s.blob(poly([(15,20),(17,20),(16,21)]))
        s.pix([(15,22),(16,22),(17,22)])
    else:
        s.body(multi(ell([9,0,15,15]),ell([17,0,23,15])))
        s.body(ell([7,10,25,25])); s.body(ell([9,21,23,31]))
        s.blob(ell([11,3,13,12])); s.blob(ell([19,3,21,12]))
        s.eye(11,15); s.eye(19,15)
        s.blob(poly([(15,19),(17,19),(16,20)]))
        s.pix([(16,21),(15,22),(17,22)])
        s.white([] and None or (lambda d: None))
        s.pix([(15,23),(15,24),(17,23),(17,24),(16,23)])
        s.blob(ell([8,28,13,31])); s.blob(ell([19,28,24,31]))
    return s

def egg_shape(d):
    import math
    pts=[]; cx=16; top=3.2; bot=29.4; a=(bot-top)/2; c=top+a; b=8.6; k=0.28
    for i in range(0,360,3):
        t=math.radians(i); y=c+a*math.sin(t)
        u=(y-c)/a
        x=cx+b*math.cos(t)*(1+k*u)
        pts.append((x,y))
    d.polygon(pts,fill=1)
def egg():
    s=S(); s.body(egg_shape)
    s.blob(multi(ell([11,8,13,10]),ell([18,9,21,12]),ell([11,21,14,24]),ell([18,24,20,26])))
    return s.px
def egg_cracks():
    """Egg frames = crack level 0..2 (closer to hatching)."""
    e0=egg()
    e1=e0.copy()
    for x,y in [(9,16),(10,17),(11,16),(12,17),(13,16),(14,17)]: e1[y,x]=True
    e2=e1.copy()
    for x,y in [(15,16),(16,17),(17,16),(18,17),(19,16),(20,17),(21,16),(22,17),(12,18),(12,19),(11,20),(16,15),(16,14),(17,13)]: e2[y,x]=True
    e2[16:18,9:23]&=True
    return [e0,e1,e2]

def dead():
    s=S()
    s.body(lambda d: d.rounded_rectangle([8,4,24,28],radius=7,fill=1))
    s.blob(multi(lambda d: d.rectangle([15,9,17,22],fill=1),lambda d: d.rectangle([11,12,21,14],fill=1)))
    s.blob(lambda d: d.rectangle([3,29,29,30],fill=1))
    s.pix([(6,28),(7,27),(26,28),(27,27),(25,27)])
    return s.px

PETS=[chicken,cat,dog,dragon,bunny]
def build():
    """returns sprites[type][stage][frame] -> bool array"""
    out=[]
    for f in PETS:
        b=f(True); a=f(False)
        stages=[]
        stages.append(egg_cracks())
        sb = f(True, tail=False) if f is cat else b  # shell stage: body hidden, so no tail
        stages.append([shell(sb.px),shell(blink(sb)),shell(sb.px)])
        stages.append([b.px,blink(b),b.px])
        stages.append([a.px,blink(a),a.px])
        g=glasses(a); stages.append([g,g & ~a.px | blink(a) & glasses(a), g])
        out.append(stages)
    return out
if __name__=='__main__':
    sp=build(); sc=5; pad=6
    img=Image.new('L',(5*(N*sc+pad*2),6*(N*sc+pad*2)),255); d=ImageDraw.Draw(img)
    for t in range(5):
        for st in range(5):
            a=sp[t][st][0]
            for y in range(N):
                for x in range(N):
                    if a[y,x]:
                        X=t*(N*sc+2*pad)+pad+x*sc; Y=st*(N*sc+2*pad)+pad+y*sc
                        d.rectangle([X,Y,X+sc-1,Y+sc-1],fill=0)
    dd=dead()
    for y in range(N):
        for x in range(N):
            if dd[y,x]:
                X=pad+x*sc; Y=5*(N*sc+2*pad)+pad+y*sc; d.rectangle([X,Y,X+sc-1,Y+sc-1],fill=0)
    img.save('/tmp/newpets.png')
