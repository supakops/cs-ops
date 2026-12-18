from PIL import Image, ImageFilter
import numpy as np
from scipy import ndimage
src=Image.open('/mnt/user-data/uploads/2c908f7f-image.webp').convert('RGB')
UP=4
big=src.resize((src.width*UP,src.height*UP),Image.LANCZOS)
big=big.filter(ImageFilter.UnsharpMask(radius=3.0,percent=110,threshold=1))
big=big.filter(ImageFilter.UnsharpMask(radius=1.2,percent=60,threshold=0))
im=np.array(big).astype(np.float32)
bg=np.array([13,17,25],np.float32)
d=np.sqrt(((im-bg)**2).sum(2))
rows=[(100,191),(225,316),(351,443),(475,569),(597,699)]
cols=[(92,208),(296,421),(498,638),(704,848),(909,1060),(1117,1268)]
SC=2.6/UP; CW,CH=384,288
src_d=np.sqrt(((np.array(src).astype(np.float32)-bg)**2).sum(2))
i=0
for (y0,y1) in rows:
    for (x0,x1) in cols:
        i+=1
        m=src_d[y0:y1,x0:x1]>22; ys,xs=np.where(m)
        by0,by1,bx0,bx1=(y0+ys.min()-3)*UP,(y0+ys.max()+4)*UP,(x0+xs.min()-3)*UP,(x0+xs.max()+4)*UP
        crop=im[by0:by1,bx0:bx1]; dd=d[by0:by1,bx0:bx1]
        low=dd<20
        lab,n=ndimage.label(low)
        border=set(lab[0,:])|set(lab[-1,:])|set(lab[:,0])|set(lab[:,-1]); border.discard(0)
        ext=np.isin(lab,list(border))
        near=ndimage.binary_dilation(ext,iterations=2*UP)
        soft=np.clip((dd-6)/26,0,1)
        a=np.where(near,soft,1.0)
        a=np.where(ext&(dd<12),0,a)
        aa=np.maximum(a,1e-3)[...,None]
        col=np.clip((crop-bg*(1-a[...,None]))/aa,0,255)
        img=Image.fromarray(np.dstack([col,a*255]).astype(np.uint8),'RGBA')
        img=img.resize((round(img.width*SC),round(img.height*SC)),Image.LANCZOS)
        can=Image.new('RGBA',(CW,CH),(0,0,0,0))
        can.alpha_composite(img,((CW-img.width)//2,(CH-img.height)//2))
        can.save(f'hd/day_{i}.png')
print('ok')
