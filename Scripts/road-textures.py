"""Author original foliage cards and a tileable asphalt field. Requires NumPy + Pillow."""
from pathlib import Path
from PIL import Image, ImageDraw
import numpy as np
import math, random
root=Path(__file__).resolve().parents[1]/'Data'/'RoadTextures'
root.mkdir(exist_ok=True)
random.seed(21701)
np.random.seed(21701)
rand=random.uniform
res=1024
canopy=Image.new('RGBA',(res,res),(86,97,40,0))
draw=ImageDraw.Draw(canopy)
# Irregular sprays radiate from a woody inner core. Every leaf is a curved
# lanceolate blade with a slightly lighter tip and an individual orientation.
for spray in range(72):
    a=spray*2.39996
    extent=rand(205,400)
    x,y=510+math.cos(a)*extent,510+math.sin(a)*extent
    draw.line((510,510,x,y),fill=(72,63,39,255),width=random.randint(2,5))
    for sub in range(10):
        off=rand(-1,1)
        t=rand(.1,1.0)
        u=510+(x-510)*t+off*72*math.cos(a+1.4)
        v=510+(y-510)*t+off*72*math.sin(a+1.4)
        draw.line((510+(x-510)*t,510+(y-510)*t,u,v),fill=(80,67,42,255),width=2)
        light=rand(.58,1.42)
        for leaf in range(random.randint(9,34)):
            px,py=random.gauss(u,28),random.gauss(v,27)
            q=rand(0,6.28)
            r=rand(6.,20.)
            dx,dy=math.cos(q)*r,math.sin(q)*r
            tint=light*rand(.66,1.29)
            fill=tuple(int(c*tint) for c in (85,104,46))+(255,)
            draw.polygon([(px+dx,py+dy),(px+.5*dy,py-.5*dx),
                          (px-dx*.84,py-dy*.84),(px-.33*dy,py+.33*dx)],fill=fill)
            if r>14: draw.line((px,py,px+dx,py+dy),fill=(125,134,59,232),width=1)
canopy.save(root/'T_JDCanopy.png')
# Wrap interpolation at every octave. Texture coverage is 6.5 × 6.5 metres.
def octave(n):
    plane=np.random.standard_normal((n,n))
    s=np.arange(res)*n/res
    i,j=np.floor(s).astype(int),(np.floor(s).astype(int)+1)%n
    k=s-i
    b=plane[i,:].T*(1-k)+plane[j,:].T*k
    return b[i,:].T*(1-k)+b[j,:].T*k
field=86.+sum(a*octave(n) for a,n in [(4,4),(3,8),(3,32),(4,78),(5,228),(8,562),(17,1024)])
canvas=Image.fromarray(np.clip(np.stack([field*.974,field*.992,field*1.01],axis=-1),23,178).astype('uint8'))
draw=ImageDraw.Draw(canvas)
for i in range(15500):
    x,y=rand(2,1022),rand(2,1022)
    c=random.randint(55,138)
    draw.line((x,y,x+rand(-2,2),y+rand(-1.5,1.5)),width=1,fill=(c,c,c))
for i in range(6):
    x,y=rand(155,895),rand(155,895)
    a=rand(0,6.28)
    for j in range(32):
        nx=x+math.sin(a)*rand(1,6)
        ny=y+math.cos(a)*rand(1,6)
        draw.line((x,y,nx,ny),fill=(57,57,57),width=random.choice((1,1,2)))
        a+=rand(-.94,.94)
        x,y=nx,ny
canvas.save(root/'T_JDAsphalt.png')
