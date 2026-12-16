"""Injection-moulded headlamp cover. R,G encode slopes, B is scattering density."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter
import numpy as np

def generate():
    rng=np.random.default_rng(4601)
    w,h=1024,512
    u,v=np.meshgrid((np.arange(w)+.5)/w,(np.arange(h)+.5)/h)
    # Approximate the 380 x 144 mm aperture. The optical axis remains clear.
    d=np.minimum(np.minimum(u,1-u)*380.,np.minimum(v,1-v)*144.)
    lip=np.exp(-((d-4.)/1.2)**2)+.44*np.exp(-((d-8.)/.69)**2)
    blend=np.clip((13.-d)/11.,0.,1.)
    knurl=.5+.5*np.cos(u*2.*np.pi*115.+np.sin(v*6.)*.42)
    crease=np.exp(-((v-.91-.025*u)/.009)**2)
    ridges=(knurl-.5)*blend
    # Subtle mould waviness changes the reflected environment as the camera moves.
    wave=np.sin(8*u+v*.38)*np.sin(5*v+.4*u)+.26*np.sin(25*u-9*v)
    depth=.076*wave+.066*lip+.05*ridges+.019*crease
    dust=Image.new('L',(w,h))
    draw=ImageDraw.Draw(dust)
    for x,y in rng.random((410,2)):
        x,y=x*w,y*h
        r=.33+1.1*rng.random()**3
        draw.ellipse((x-r,y-r,x+r,y+r),fill=rng.integers(24,210).item())
    for _ in range(25):
        x,y=rng.random(2)*[w,h]
        draw.arc((x-116,y-230,x+116,y+230),245,245+rng.uniform(5,24),int(rng.integers(15,62)))
    wear=np.asarray(dust.filter(ImageFilter.GaussianBlur(.56)))/255.
    dy,dx=np.gradient(depth+.016*wear,144./h,380./w)
    scatter=.45*lip+(.13+.23*knurl)*blend+wear+.16*crease+.01*wave+.018
    packed=np.stack([.5+dx*5.,.5+dy*5.,scatter],axis=2)
    out=Path(__file__).resolve().parents[1]/'Data/CarArt/T_JDOpticalCover.png'
    Image.fromarray(np.round(np.clip(packed,0,1)*255).astype('uint8')).save(out)
    print(out)
if __name__=='__main__': generate()
