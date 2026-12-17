import numpy as np
from PIL import Image, ImageDraw
N=48
body=[(14,41),(17,29),(15,26),(11,25),(7,23),(5,20),(6,17),(10,13),(14,10),(16,6),(18,3),(20,7),(23,5),(25,9),(30,12),(34,17),(36,24),(36,31),(35,41)]
base=[(8,40),(40,40),(40,45),(8,45)]
def mask(shapes):
    img=Image.new('1',(N,N),0); d=ImageDraw.Draw(img)
    for sh in shapes: d.polygon(sh,fill=1)
    return np.array(img,bool)
def erode(a,k=1):
    for _ in range(k):
        b=a.copy(); b[1:,:]&=a[:-1,:]; b[:-1,:]&=a[1:,:]; b[:,1:]&=a[:,:-1]; b[:,:-1]&=a[:,1:]; a=b
    return a
def feats(d, col):
    d.ellipse([13,13,16,16],fill=col)                    # eye
    d.line([(7,20),(9,21)],fill=col,width=1)             # mouth
    d.line([(22,9),(27,14),(30,21),(31,30)],fill=col,width=2)  # mane
def knight(white):
    m=mask([body,base])
    if white:
        black=(m & ~erode(m,2)) | mask([base])   # solid base like the other pieces
    else:
        black=m.copy()
    img=Image.fromarray(black.astype(np.uint8)*255).convert('L'); d=ImageDraw.Draw(img)
    feats(d, 255 if white else 0)
    a=np.array(img)>0  # black pixels
    if white: pass
    else:
        img2=Image.fromarray(a.astype(np.uint8)*255); d2=ImageDraw.Draw(img2); feats(d2,0)
        a=np.array(img2)>0
    return a
w=knight(True); b=knight(False)
# black piece features should be white (holes): redo
img=Image.fromarray(mask([body,base]).astype(np.uint8)*255); d=ImageDraw.Draw(img); feats(d,0); b=np.array(img)>0
prev=np.hstack([np.pad(~w,2,constant_values=True),np.pad(~b,2,constant_values=True)])
Image.fromarray(prev.astype(np.uint8)*255).resize((prev.shape[1]*6,prev.shape[0]*6),Image.NEAREST).save('/tmp/knight.png')
np.save('/tmp/kw.npy',w); np.save('/tmp/kb.npy',b)
