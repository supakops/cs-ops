from PIL import Image
import numpy as np, math
FW,FH=192,144; F=24; GC=6   # frames of the light sweep: 24, 6 per row, half the badge resolution
for d in range(7,31):
    al=np.array(Image.open(f'hd/day_{d}.png').resize((FW,FH),Image.LANCZOS))[...,3].astype(np.float32)/255
    sheet=np.zeros((FH*(F//GC),FW*GC,4),np.uint8)
    yy,xx=np.mgrid[0:FH,0:FW]
    for f in range(F):
        pos=-60+(FW+120)*f/(F-1)
        dist=np.abs((xx-pos)*math.cos(math.radians(25))+(yy-FH/2)*math.sin(math.radians(25)))
        band=np.clip(1-dist/16,0,1)**1.5
        fr=np.zeros((FH,FW,4),np.uint8); fr[...,:3]=255; fr[...,3]=(band*al*0.75*255).astype(np.uint8)
        r,c=divmod(f,GC)
        sheet[r*FH:(r+1)*FH,c*FW:(c+1)*FW]=fr
    Image.fromarray(sheet,'RGBA').save(f'hd/shine_{d}.png')
print('ok')
