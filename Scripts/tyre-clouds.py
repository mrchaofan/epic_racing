"""Draw original disjoint banks of advected tyre smoke, dirt haze and grit."""
from PIL import Image,ImageDraw,ImageFilter
from pathlib import Path
import numpy as np

n=384
rng=np.random.default_rng(71093)
atlas=Image.new('RGBA',(2048,2048),(194,194,194,0))
def noise(level):
    a=rng.standard_normal((level,level)).astype('f')
    return np.asarray(Image.fromarray(a).resize((n,n),Image.Resampling.BICUBIC))
def smooth(a):
    a=np.clip(a,0,1)
    return a*a*(3.-2.*a)
t=np.linspace(-1,1,n,dtype='f')
x,y=np.meshgrid(t,t)
for i in range(16):
    if i==15:
        # Small angular chips occupy a separate cell for ballistic debris.
        d=Image.new('RGBA',(n,n),(154,164,170,0))
        a=ImageDraw.Draw(d)
        a.polygon([(45,141),(151,56),(307,118),(362,247),(185,302),(82,222)],(139,144,146,248))
        a.polygon([(45,141),(151,56),(307,118),(191,152)],(224,228,232,225))
        a.polygon([(191,152),(307,118),(362,247),(185,302)],(177,174,171,241))
        cell=d.filter(ImageFilter.GaussianBlur(7.2))
    else:
        field=sum(noise(k)*v for k,v in [(5,.47),(9,.297),(16,.206),(32,.117),(64,.063),(128,.027)])
        u=x+.143*noise(4)+.072*noise(9)+.03*field
        v=y+.151*noise(4)+.053*noise(9)-.03*field
        density=np.zeros_like(x)
        loose=i>=11
        for j in range(9):
            px,py=rng.uniform(-.42,.42,2)
            a,b=rng.uniform(.23,.53,2)
            density+=np.exp(-(((u-px)/a)**2+((v-py)/b)**2))*rng.uniform(.36,.97)
        density/=np.percentile(density,97)
        # Frayed edges fade well before the tile perimeter even in reduced mips.
        falloff=smooth((.955-np.maximum(abs(x),abs(y)))*3.25)
        alpha=np.clip(density*(.68+.33*field),0,.94)*falloff
        if loose:alpha*=np.clip(.9+.18*noise(65),.45,1.)
        value=np.clip(207+23*field-15*density,112,239)
        cell=Image.fromarray(np.uint8(np.dstack([value,value,value,255*alpha])))
    atlas.paste(cell.resize((512,512),Image.Resampling.LANCZOS),(512*(i%4),512*(i//4)))
out=Path(__file__).resolve().parents[1]/'Data'/'RoadTextures'/'T_JDTyreClouds.png'
atlas.save(out,compress_level=2)
