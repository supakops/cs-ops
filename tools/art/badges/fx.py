from PIL import Image
import numpy as np, math, cairocffi as cairo
CW,CH=192,144; F=12
for dnum in range(7,31):
    a=np.array(Image.open(f'day_{dnum}.png'))[...,3].astype(np.float32)/255
    sheet=np.zeros((CH,CW*F,4),np.uint8)
    yy,xx=np.mgrid[0:CH,0:CW]
    for f in range(F):
        pos=-60+(CW+120)*f/(F-1)
        dist=np.abs((xx-pos)*math.cos(math.radians(25))+(yy-CH/2)*math.sin(math.radians(25)))
        band=np.clip(1-dist/16,0,1)**1.5
        al=(band*a*0.75*255).astype(np.uint8)
        fr=np.zeros((CH,CW,4),np.uint8); fr[...,:3]=255; fr[...,3]=al
        sheet[:,f*CW:(f+1)*CW]=fr
    Image.fromarray(sheet,'RGBA').save(f'shine_{dnum}.png')
# white glow
s=cairo.ImageSurface(cairo.FORMAT_ARGB32,128,128); c=cairo.Context(s)
g=cairo.RadialGradient(64,64,6,64,64,64); g.add_color_stop_rgba(0,1,1,1,0.9); g.add_color_stop_rgba(0.45,1,1,1,0.35); g.add_color_stop_rgba(1,1,1,1,0)
c.set_source(g); c.paint(); s.write_to_png('glow.png')
# light rays (two variants, offset half a ray)
for v in range(2):
    s=cairo.ImageSurface(cairo.FORMAT_ARGB32,256,256); c=cairo.Context(s)
    n=14
    for i in range(n):
        a0=(i+v*0.5)*2*math.pi/n
        c.move_to(128,128); c.arc(128,128,128,a0-0.07,a0+0.07); c.close_path()
        g=cairo.RadialGradient(128,128,10,128,128,128); g.add_color_stop_rgba(0,1,1,1,0.0); g.add_color_stop_rgba(0.25,1,1,1,0.6); g.add_color_stop_rgba(1,1,1,1,0)
        c.set_source(g); c.fill()
    s.write_to_png(f'rays_{v}.png')
print('ok')
