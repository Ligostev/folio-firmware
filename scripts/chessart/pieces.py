# Original Staunton-style chess set, 48x48, upright. Generated, not traced.
import numpy as np
from PIL import Image, ImageDraw
N=48
def M(fn):
    img=Image.new('1',(N,N),0); d=ImageDraw.Draw(img); fn(d); return np.array(img,bool)
def erode(a,k):
    for _ in range(k):
        b=a.copy(); b[1:,:]&=a[:-1,:]; b[:-1,:]&=a[1:,:]; b[:,1:]&=a[:,:-1]; b[:,:-1]&=a[:,1:]; a=b
    return a
def base(d):
    d.rectangle([9,42,39,46],fill=1)        # plinth
    d.rectangle([12,39,36,42],fill=1)       # step
def collar(d,y,w):                          # ring under the head
    d.rounded_rectangle([24-w,y,24+w,y+3],radius=1,fill=1)
def body(d,top,topw,bot=39,botw=11):
    d.polygon([(24-topw,top),(24+topw,top),(24+botw,bot),(24-botw,bot)],fill=1)

def pawn(d):
    d.ellipse([18,6,30,18],fill=1); collar(d,18,8); body(d,21,4,39,9); base(d)
def rook(d):
    d.rectangle([14,6,34,14],fill=1)
    for x0 in (18,23,28): d.rectangle([x0,6,x0+2,9],fill=0)   # crenels
    collar(d,14,10); body(d,17,7,39,10); base(d)
def rook_cut(d,c):
    for x0 in (18,23,28): d.rectangle([x0,6,x0+2,9],fill=c)
def bishop(d):
    d.ellipse([22,2,26,6],fill=1)
    d.polygon([(24,5),(30,12),(30,17),(18,17),(18,12)],fill=1)
    d.ellipse([18,8,30,21],fill=1)
    collar(d,20,8); body(d,23,4,39,10); base(d)
def bishop_cut(d,c): d.line([(21,15),(27,9)],fill=c,width=2)
def queen(d):
    for x in (13,19,24,29,35): d.ellipse([x-2,2,x+2,6],fill=1)
    d.polygon([(13,5),(17,15),(19,5),(22,14),(24,4),(26,14),(29,5),(31,15),(35,5),(33,19),(15,19)],fill=1)
    collar(d,18,10); body(d,22,5,39,11); base(d)
def king(d):
    d.rectangle([23,0,25,8],fill=1); d.rectangle([20,2,28,4],fill=1)   # cross
    d.polygon([(15,9),(33,9),(31,19),(17,19)],fill=1)                  # crown
    collar(d,18,10); body(d,22,5,39,11); base(d)
def knight(d):
    d.polygon([(15,40),(17,29),(15,26),(11,25),(7,23),(5,20),(6,17),(10,13),(14,10),(16,6),(18,3),(20,7),(23,5),(25,9),(30,12),(34,17),(36,24),(36,31),(35,40)],fill=1)
    base(d)
def knight_cut(d,c):
    d.ellipse([13,13,16,16],fill=c); d.line([(7,20),(9,21)],fill=c)
    d.line([(22,9),(27,14),(30,21),(31,30)],fill=c,width=2)

PIECES=[('KING',king,None),('QUEEN',queen,None),('ROOK',rook,None),('BISHOP',bishop,bishop_cut),('KNIGHT',knight,knight_cut),('PAWN',pawn,None)]

def render(fn,cut,white):
    m=M(fn)
    if white:
        out=m & ~erode(m,2)
        # keep inner lines of collar / plinth visible
        out|= M(lambda d:(d.line([(12,42),(36,42)],fill=1)))&m
        img=Image.fromarray(out.astype(np.uint8)*255); d=ImageDraw.Draw(img)
        if cut: cut(d,255)
        if fn is king:  # thin cross reads better solid
            d.rectangle([23,0,25,8],fill=255); d.rectangle([20,2,28,4],fill=255)
    else:
        img=Image.fromarray(m.astype(np.uint8)*255); d=ImageDraw.Draw(img)
        if cut: cut(d,0)
    return np.array(img)>0   # True = black pixel

def all_pieces():
    return {('W' if w else 'B')+'_'+n:render(fn,cut,w) for n,fn,cut in PIECES for w in (True,False)}

if __name__=='__main__':
    p=all_pieces()
    rows=[]
    for c in 'WB':
        rows.append(np.hstack([np.pad(~p[c+'_'+n],3,constant_values=True) for n,_,_ in PIECES]))
    a=np.vstack(rows)
    Image.fromarray(a.astype(np.uint8)*255).resize((a.shape[1]*4,a.shape[0]*4),Image.NEAREST).save('/tmp/set.png')
