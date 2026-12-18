from PIL import Image
import numpy as np, colorsys
from scipy import ndimage
def load(d): return np.array(Image.open(f'day_{d}.png')).astype(np.float32)
def save(d,a): Image.fromarray(np.clip(a,0,255).astype(np.uint8),'RGBA').save(f'day_{d}.png')
# 1) thin ground lines (shadow strokes under some badges): remove flat, thin, separate pieces
for d in range(1,31):
    a=load(d); al=a[...,3]>60
    lab,n=ndimage.label(al)
    for i,sl in enumerate(ndimage.find_objects(lab),1):
        h=sl[0].stop-sl[0].start; w=sl[1].stop-sl[1].start
        if h<=5 and w>=12:
            a[...,3][lab==i]=0
    # faint leftovers below everything
    save(d,a)
# 2) stars of the emerald badges (days 10-12) in emerald instead of gold
def rgb2hsv(r):
    import matplotlib.colors as mc
    return mc.rgb_to_hsv(r/255.0)
import matplotlib.colors as mc
seeds={10:[(97,113)],11:[(81,113),(108,113)],12:[(74,112),(96,112),(118,112)]}
for d,cs in seeds.items():
    a=load(d); rgb=a[...,:3]/255.0; hsv=mc.rgb_to_hsv(rgb)
    H,W=hsv.shape[:2]; yy,xx=np.mgrid[0:H,0:W]
    gold=(hsv[...,0]>0.08)&(hsv[...,0]<0.17)&(hsv[...,1]>0.25)&(a[...,3]>10)
    # refine each center on the gold pixels around it
    mask=np.zeros((H,W),bool)
    for (cx,cy) in cs:
        win=gold&((xx-cx)**2+(yy-cy)**2<15**2)
        if win.any():
            cy2,cx2=yy[win].mean(),xx[win].mean()
        else: cx2,cy2=cx,cy
        mask|=gold&((xx-cx2)**2+(yy-cy2)**2<12.5**2)
    h=hsv.copy()
    h[...,0]=np.where(mask,0.42,h[...,0])          # emerald hue
    h[...,1]=np.where(mask,np.clip(h[...,1]*1.05,0,1),h[...,1])
    a[...,:3]=mc.hsv_to_rgb(h)*255
    save(d,a)
print('ok')
