"""Original service livery. The four projection charts are in Patrol.inl."""
from pathlib import Path
import runpy

import numpy as np
from PIL import Image,ImageDraw,ImageFont

ROOT=Path(__file__).resolve().parents[1]/'Data'/'Patrol'
ROOT.mkdir(parents=True,exist_ok=True)
rng=np.random.default_rng(268)
white=(233,236,237)
navy=(30,65,106)
blue=(54,105,153)
light_blue=(89,141,180)
gold=(218,180,95)
atlas=Image.new('RGB',(2048,2048),white)
d=ImageDraw.Draw(atlas)


def save(im,name,amount):
    noise=rng.normal(0,amount,(im.height,im.width,1)).astype('f')
    Image.fromarray(np.clip(np.asarray(im)+noise,0,255).astype('uint8')).save(ROOT/f'T_JDPatrol{name}.png')


def text(draw,point,string,size,color,zh=False,weight=0):
    font='STHeiti Medium.ttc' if zh else 'Supplemental/DIN Alternate Bold.ttf'
    face=ImageFont.truetype('/System/Library/Fonts/'+font,size)
    x,y=point
    l,t,r,b=draw.textbbox((0,0),string,font=face)
    draw.text((x-(l+r)/2,y-(t+b)/2),string,font=face,fill=color,stroke_width=weight)


def shield(x,y):
    size=.76
    for k,color in ((1,navy),(.91,gold),(.84,navy)):
        d.polygon([(x+dx*k*size,y+dy*k*size) for dx,dy in
                   ((-48,-55),(0,-64),(48,-55),(43,5),(33,29),(0,57),(-33,29),(-43,5))],color)
    def detail(points,color):
        d.polygon([(x+dx*size,y+dy*size) for dx,dy in points],color)
    detail([(-13,26),(-4,-19),(4,-19),(13,26)],white)
    for i in (-1,1):
        for j in range(3):
            detail([(i*8,-15+j*9),(i*32,-24+j*9),(i*29,-16+j*9),(i*9,-8+j*9)],gold)


for side in (-1,1):
    def pos(x,z):
        return ((256+x*side)*4, ((320 if side>0 else 160)-z)*4)
    def belt(rear,front,lower,upper,color,radius):
        left,top=pos(rear,upper)
        right,bottom=pos(front,lower)
        d.rounded_rectangle((min(left,right),top,max(left,right),bottom),radius,fill=color)

    # The two door faces share one horizontal belt. End it before the wheel arches.
    belt(-97,95,33.5,44.5,blue,9)
    belt(-95,93,43.,45.3,light_blue,4)
    # Keeping each mark on its own door leaves a clear margin at both shut lines.
    text(d,pos(40,72),'警 察',94,navy,True,1)
    text(d,pos(40,55),'P O L I C E',46,navy)
    shield(*pos(-62,70))
    text(d,pos(-62,53.5),'110',36,navy)

# Keep the bonnet lettering between its raised vent and the leading seam.
text(d,(512,(268.+187.)*4),'P O L I C E',70,navy,False,1)
text(d,(1536,(496.-52.)*4),'P O L I C E',51,navy)
save(atlas,'Body',1.6)

# Plates have their own random stream. Keep the historical optics noise seed.
runpy.run_path(str(Path(__file__).with_name('white-plates.py')))['generate_patrol'](ROOT)
for _ in range(2):
    rng.normal(0, 1.8, (256,1024,1))

# Optical wells in the front lamps, lower DRL and separate round fog lens.
row,col=np.indices((256,1024))
y=40+(col+.5)*(48/1024.)
z=84-(row+.5)*(27/256.)
height=z-61-.0033*(y-52)**2-.23*np.maximum(y-65,0)
u=((y-41)%6.3-3.15)/3.
r=np.hypot(u,(height-5.2)/2.72)
lum=33+12*np.sin(12*u)**2+33*np.exp(-((height-3.7)/4.2)**2)
lum+=77*np.exp(-((r-.79)/.12)**2)+158*np.exp(-np.square(r/.51))
lum+=17*(r<.74)*np.sin(r*45)**2
lum+=168*np.exp(-((height-1.57)/.56)**2)
lum=np.where((y>79.9)|(height>10.6),lum*.53,lum)
save(Image.fromarray(np.clip(lum,0,255).astype('uint8')).convert('RGB'),'Lamp',1.9)

row,col=np.indices((128,256))
x=(col+.5)/256
y=(row+.5)/128
# Each clear cap sits over a four-cell reflector with a narrow perimeter seal.
r=np.hypot((x*4%1-.5)*2,(y-.5)*2.25)
lum=48+15*np.cos(57*r)**2+93*np.exp(-((r-.84)/.10)**2)
lum+=193*np.exp(-np.square(r/.49))+46*(r<.68)
lum+=38*np.exp(-np.square((y-.19)/.07))
save(Image.fromarray(np.clip(lum,0,255).astype('uint8')).convert('RGB'),'LED',1.1)
