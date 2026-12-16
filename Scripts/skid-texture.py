"""Original streaks, directional tyre ribs and frayed transverse edges."""
import numpy as np
from PIL import Image
from pathlib import Path
w,h=256,1024
rng=np.random.default_rng(64701)
x=np.linspace(-1,1,w)[None,:]
y=np.arange(h)[:,None]
def smooth(a):
    a=np.clip(a,0,1)
    return a*a*(3-2*a)
def field(n,k):
    z=rng.normal(0,1,(n,k)).astype('f')
    z=np.concatenate([z,z,z],axis=0)
    return np.array(Image.fromarray(z).resize((w,h*3),Image.Resampling.BICUBIC))[h:h*2]
ink=.84+.078*field(3,102)+.072*field(19,18)+.07*field(187,46)+.055*field(h,w)
noise=field(71,6)
outline=smooth((.996-np.abs(x)+.041*noise)*7.4)
for i in [-.634,-.214,.214,.634]:
    ink*=.42+.58*smooth((abs(x-i)-.006)*21)
ink*=.9+.10*smooth(1.1+np.sin(y*2*np.pi*17/h+np.abs(x)*5.7)*1.4)
img=Image.new('RGB',(w,h),(4,5,6))
img.putalpha(Image.fromarray(np.uint8(np.clip(ink*outline*255,0,255))))
img.save(Path(__file__).resolve().parents[1]/'Data/RoadTextures/T_JDSkid.png')
