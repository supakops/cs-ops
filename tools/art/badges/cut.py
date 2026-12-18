from PIL import Image
import numpy as np
from scipy import ndimage
src=Image.open('/mnt/user-data/uploads/2c908f7f-image.webp').convert('RGB')
im=np.array(src).astype(np.float32)
bg=np.array([13,17,25],np.float32)
d=np.sqrt(((im-bg)**2).sum(2))
rows=[(100,191),(225,316),(351,443),(475,569),(597,699)]
cols=[(92,208),(296,421),(498,638),(704,848),(909,1060),(1117,1268)]
SC=1.3; CW,CH=192,144
boxes=[]
for r,(y0,y1) in enumerate(rows):
    for c,(x0,x1) in enumerate(cols):
        sub=d[y0:y1,x0:x1]
        m=sub>22
        ys,xs=np.where(m)
        boxes.append((y0+ys.min(),y0+ys.max()+1,x0+xs.min(),x0+xs.max()+1))
print(max(b[3]-b[2] for b in boxes), max(b[1]-b[0] for b in boxes))
for i,(y0,y1,x0,x1) in enumerate(boxes):
    y0-=3;y1+=3;x0-=3;x1+=3
    crop=im[y0:y1,x0:x1]; dd=d[y0:y1,x0:x1]
    low=dd<20
    lab,n=ndimage.label(low)
    border=set(lab[0,:])|set(lab[-1,:])|set(lab[:,0])|set(lab[:,-1]); border.discard(0)
    ext=np.isin(lab,list(border))
    near=ndimage.binary_dilation(ext,iterations=2)
    a=np.ones(dd.shape,np.float32)
    soft=np.clip((dd-6)/26,0,1)
    a=np.where(near,soft,a); a=np.where(ext,np.minimum(soft,0.0+soft*0.6),a)
    a=np.where(ext&(dd<12),0,a)
    aa=np.maximum(a,1e-3)[...,None]
    col=np.clip((crop-bg*(1-a[...,None]))/aa,0,255)
    rgba=np.dstack([col,a*255]).astype(np.uint8)
    img=Image.fromarray(rgba,'RGBA')
    w,h=img.size
    img=img.resize((round(w*SC),round(h*SC)),Image.LANCZOS)
    can=Image.new('RGBA',(CW,CH),(0,0,0,0))
    can.alpha_composite(img,((CW-img.width)//2,(CH-img.height)//2))
    can.save(f'day_{i+1}.png')
print('ok')
