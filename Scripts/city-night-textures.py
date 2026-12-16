"""Night-time emission aligned to the existing 8-row city atlases.

Inputs are the project's local CC0 interior panoramas and original shop signs.
The office lighting layout, fixtures, blinds and silhouettes are generated here.
"""
from pathlib import Path
from PIL import Image, ImageFilter, ImageDraw
import numpy as np
import random

root=Path(__file__).resolve().parents[1]/'Data'
dst=root/'CityTextures'
rng=random.Random(93064)
def pixels(im):return np.asarray(im,dtype=np.float32)/255.
def image(p):return Image.fromarray(np.clip(p*255+.5,0,255).astype(np.uint8))
def save(key,im):
    im.save(dst/('T_JDN'+key+'.png'),compress_level=4)
def sources():
    for title in ['decor_shop','newman_lobby','warm_restaurant','comfy_cafe']:
        with Image.open(root/'CityReference'/(title+'.jpg')) as panorama:
            panorama.draft('RGB',(3200,1600))
            yield panorama.convert('RGB').resize((4096,2048),Image.Resampling.LANCZOS)
interiors=list(sources())

# Illuminated shop interiors. Omit the daytime cloud reflections and allow the
# material's cube lookup to contribute the faint outer pane at grazing angles.
stores=Image.new('RGB',(2048,4096))
lamps=[(255,218,163),(201,221,255),(255,229,200),(255,197,147),
       (242,204,154),(251,222,184),(255,183,135),(255,219,178)]
for i in range(8):
    x=(i//4)*2048
    p=pixels(interiors[i%4].crop((x,775,x+2048,1287)))
    gray=p.mean(axis=-1,keepdims=True)
    colour=(.77*p+.23*gray)*np.float32(lamps[i])/255.
    t=(colour*.83+colour**3*.25)
    border=np.linspace(0.,1.,2048,dtype='f')[None,:,None]
    t*=.79+.21*np.sin(np.pi*border)
    stores.paste(image(t),(0,i*512))
save('Store',stores.resize((1536,3072),Image.Resampling.LANCZOS).resize((1024,2048),Image.Resampling.LANCZOS))

# The eight signs already carry their own very different substrates. Light the
# lettering independently. On the light fascia, keep the lettering opaque.
colours=[(255,208,124),(215,219,229),(249,175,120),(113,235,227),
         (197,245,160),(221,228,255),(255,154,102),(247,215,165)]
signs=Image.new('RGB',(2048,2048))
sheet=Image.open(dst/'T_JDCSign.jpg').convert('RGB')
for i,tint in enumerate(colours):
    p=pixels(sheet.crop((0,i*256,2048,i*256+256)))
    strength=p.mean(axis=-1,keepdims=True)
    if i==1:
        surface=.54*p
    else:
        lit=np.clip((strength-.43)*2.05,0,1)
        fringe=pixels(image(np.repeat(lit,3,axis=2)).filter(ImageFilter.GaussianBlur(6)))
        surface=.31*p+np.float32(tint)*(.93*lit+.23*fringe)/255.
    signs.paste(image(surface),(0,i*256))
save('Sign',signs)

# An 8x8 office sheet. Two and three-bay suites share light temperatures.
# Pairs of recessed fixtures sit above desks, mullions, curtains and blinds.
sheet=Image.new('RGB',(2048,2048))
tints=[(255,210,152),(255,220,182),(222,231,255),(179,216,255),
       (255,196,132),(247,243,224),(181,228,224)]
yy,xx=np.mgrid[0:256,0:256]
for row in range(8):
    occupied=0
    for col in range(8):
        if occupied==0:
            occupied=rng.choice([1,1,2,2,3])
            tint=np.float32(rng.choice(tints))/255.
            power=rng.choice([.043,.006,.019,.21,.35,.46,.56,.71])
        occupied-=1
        x=rng.randrange(3550)
        sample=rng.choice(interiors).crop((x,788,x+456,1300)).resize((256,256)).convert('L')
        depth=pixels(sample.filter(ImageFilter.GaussianBlur(1.38)))
        # Dark lintel, relief at the reveal and indirect ceiling spill.
        reveal=np.clip(np.minimum(xx-5,256-xx)/12.,0,1)*np.clip((yy-8)/19.,0,1)
        p=(.21+.88*depth)*(.29+.85*np.exp(-((yy-72.)/118.)**2))
        p*=.49+.51*reveal
        p[yy>229]*=.36
        layer=image(p*tint[0])
        ink=ImageDraw.Draw(layer)
        y=rng.randint(30,62)
        if rng.random()<.78:
            for x in (rng.randint(-42,59),rng.randint(139,226)):
                ink.polygon([(x,y),(x+87,y),(x+78,y+6),(x+5,y+6)],254)
                ink.rectangle((x+17,y+18,x+69,y+21),211)
        for _ in range(rng.randint(0,2)):
            x=rng.randint(-16,220)
            y=rng.randint(113,178)
            ink.rectangle((x,y,x+37,y+27),27)
            ink.rectangle((x+16,y+24,x+21,y+53),26)
            ink.rectangle((x-21,y+46,x+74,y+53),22)
        if rng.random()<.42:
            x=rng.randint(14,209)
            ink.rectangle((x,14,x+rng.randint(5,14),245),16)
        if rng.random()<.51:
            end=rng.randint(28,219)
            q=ImageDraw.Draw(layer)
            for y in range(12,end,7):
                q.line((7,y,254,y),rng.randint(49,99),width=2)
            q.line((6,end,254,end),33,width=4)
        values=pixels(layer)
        shade=values+.31*pixels(layer.filter(ImageFilter.GaussianBlur(5)))
        shade[:,0:6]=.014
        shade[:9]=.01
        shade[244:]=.012
        win=shade[:,:,None]*power*rng.uniform(.91,1.12)*tint
        sheet.paste(image(win),(col*256,row*256))
save('Glass',sheet)
