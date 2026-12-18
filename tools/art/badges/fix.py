from PIL import Image
import numpy as np, matplotlib.colors as mc
from scipy import ndimage
K=2  # canvas scale vs the first cut (192x144)
def load(d): return np.array(Image.open(f'hd/day_{d}.png')).astype(np.float32)
def save(d,a): Image.fromarray(np.clip(a,0,255).astype(np.uint8),'RGBA').save(f'hd/day_{d}.png')
for d in range(1,31):
    a=load(d); al=a[...,3]>8
    lab,n=ndimage.label(al)
    if n:
        sizes=ndimage.sum(al,lab,range(1,n+1)); main=np.argmax(sizes)+1
        for i,sl in enumerate(ndimage.find_objects(lab),1):
            if i==main: continue
            h=sl[0].stop-sl[0].start; w=sl[1].stop-sl[1].start
            if (h<=6*K and w>=10*K) or sizes[i-1]<6*K*K: a[...,3][lab==i]=0
    save(d,a)
a=load(12); a[129*K:,:,3]=0; save(12,a)
def recolor(d,seeds,hue_fn,r=12.5):
    a=load(d); hsv=mc.rgb_to_hsv(a[...,:3]/255); H,W=hsv.shape[:2]; yy,xx=np.mgrid[0:H,0:W]
    gold=(hsv[...,0]>0.07)&(hsv[...,0]<0.18)&(hsv[...,1]>0.2)&(a[...,3]>10)
    m=np.zeros((H,W),bool)
    for cx,cy in seeds:
        cx*=K;cy*=K
        win=gold&((xx-cx)**2+(yy-cy)**2<(15*K)**2)
        if win.any(): cy,cx=yy[win].mean(),xx[win].mean()
        m|=gold&((xx-cx)**2+(yy-cy)**2<(r*K)**2)
    hue,satk=hue_fn
    hsv[...,0]=np.where(m,hue,hsv[...,0]); hsv[...,1]=np.where(m,np.clip(hsv[...,1]*satk,0,1),hsv[...,1])
    a[...,:3]=mc.hsv_to_rgb(hsv)*255; save(d,a)
recolor(10,[(97,113)],(0.42,1.05)); recolor(11,[(81,113),(108,113)],(0.42,1.05)); recolor(12,[(74,112),(96,112),(118,112)],(0.42,1.05))
recolor(16,[(96,116)],(0.96,0.85),12)
print('ok')
