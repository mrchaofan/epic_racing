"""Radial sidewall mould, road dust and asymmetric tread. No external tire scans."""
from pathlib import Path
from PIL import Image,ImageDraw,ImageFilter,ImageFont
import numpy as np,random

root=Path(__file__).resolve().parents[1]/'Data/CarArt'
rng=np.random.default_rng(32711)
random.seed(31409)
W,H=4096,1024
# UV rows 32..272 run from the outer shoulder in to the bead. Rows
# 320..960 run from +10.5 cm to -10.5 cm across the entire road surface.
def noise(w,h):
    a=rng.standard_normal((h,w)).astype('f')
    sx,sy=2*W//w,2*H//h
    img=Image.fromarray(np.pad(a,2,'wrap')).resize((W+2*sx,H+2*sy),Image.Resampling.BICUBIC)
    return np.asarray(img.crop((sx,sy,W+sx,H+sy)))
def font(face,size):
    return ImageFont.truetype('/System/Library/Fonts/Supplemental/'+face+'.ttf',size)
def smooth(im,r):
    return np.asarray(im.filter(ImageFilter.GaussianBlur(r)),dtype='f')/255.
def save(img,key):
    Image.fromarray(np.clip(img,0,255).astype('uint8')).save(root/f'T_JDTire{key}.png',compress_level=2)

# Raised letters, ribs and the mould's batch tablets are embossed into the normal.
side=Image.new('L',(W,H))
d=ImageDraw.Draw(side)
for y,w,c in [(71,2,99),(83,3,105),(88,2,175),(102,2,109),
              (199,1,141),(202,2,192),(227,4,166),(234,2,138),(249,4,146)]:
    d.line((0,y,W,y),c,width=w)
for i in range(-1,513):
    x=i*8
    d.line((x,209,x+9,224),137,2)
for i in range(-1,129):
    x=i*32
    d.line((x,63,x+9,81),125,2)
for x,title,y,size in [(440,'APEX  RS',148,91),(1220,'RADIAL',148,91),
                       (2048,'Capital Racing',134,76),(2918,'SPORT  GT',148,91),(3660,'OUTSIDE',148,91)]:
    d.text((x,y),title,220,font('Arial Narrow Bold Italic',size),anchor='mm',stroke_width=3)
    d.text((x,188),'STEEL BELTED     •     TUBELESS     •     HIGH PERFORMANCE',166,
           font('Arial Narrow Bold',16),anchor='mm',stroke_width=1)
for x in (850,1575,2538,3343):
    for k in range(3):
        dx=x+11*k
        d.polygon([(dx-64,122),(dx-22,150),(dx-64,181),(dx-51,151)],145+k*25)
    d.rounded_rectangle((x+9,115,x+101,172),radius=9,outline=173,width=3)
    d.text((x+55,144),'4625',165,font('DIN Alternate Bold',30),anchor='mm')
for x in range(64,W,256):
    d.polygon([(x-8,87),(x,73),(x+8,87)],172)
# Interrupted lateral cuts at the shoulder and oblique sipes crossing each rib.
slots=Image.new('L',(W,H))
d=ImageDraw.Draw(slots)
for i in range(-2,67):
    x=64*i
    for s in (-1,1):
        # Offset opposite shoulder blocks, so the axle does not read as mirrored.
        j=x+(28 if s>0 else 0)+4*np.sin(1.2*i)
        outer=640+s*320
        d.line([(j,outer+8*s),(j+12,outer-44*s),(j+26,outer-80*s),(j+25,outer-109*s)],255,10,joint='curve')
        d.line([(j+31,outer),(j+43,outer-52*s),(j+51,outer-76*s)],188,3)
        d.line([(j+29,outer-118*s),(j+42,outer-148*s),(j+35,outer-178*s),(j+54,outer-212*s)],242,6)
        d.line((j+10,outer-136*s,j+19,outer-177*s),177,2)
        d.line((j+44,outer-239*s,j+65,outer-270*s),221,5)
    d.line((x+3,606,x+22,639,x+16,659),210,4)
    d.line((x,32,x+14,58,x+28,64),244,8)
    d.line((x+30,32,x+41,50),185,3)
# Scuffing follows the sidewall circumference. Broad dust stains are baked
# into the rubber, so both accumulated dust and scuffs spin with the wheel.
scuff=Image.new('L',(W,H))
d=ImageDraw.Draw(scuff)
for _ in range(135):
    x=random.randrange(75,W-210);y=random.randint(55,236)
    for j in range(random.randint(1,9)):
        h=y+random.gauss(0,4);w=random.randint(14,132)
        d.line((x,h,x+w,h+random.uniform(-3,3)),random.randint(28,141),random.choice([1,1,2]))
marks=smooth(scuff,.56)
fine=noise(2048,512)
dustCloud=noise(64,16)
pebble=noise(512,128)
grain=rng.standard_normal((H,W)).astype('f')
yy=np.arange(H,dtype='f')[:,None]
tread=(yy>296)
ribs=smooth(side,.71)
inner=smooth(slots,.67)
edges=smooth(slots,2.3)
# Centre positions and groove shoulder widths match the lathe cut in CarArt.cpp.
distance=np.abs((640.-yy)*10.5/320.)
depth=np.minimum(abs(distance-2.25),abs(distance-6.8))
valley=np.where(tread,np.clip((.61-depth)/.36,0,1),0)
lip=np.exp(-((depth-.61)/.14)**2)
dust=np.clip(.21+.14*dustCloud+.102*pebble+.067*fine+.035*grain,0,.81)
bead=np.clip((yy-214)/55.,0,1)
shoulder=np.clip((110.-yy)/70.,0,1)
dust*=np.where(tread,.63+.34*valley,.64+.56*shoulder+.7*bead)
dust+=.42*marks
wear=np.exp(-np.square((distance-3.68)/1.44))+.75*np.exp(-np.square((distance-8.6)/1.43))
rubber=np.where(tread,42.5+wear*3.5+lip*1.5,39.+ribs*14+marks*16+shoulder*3.6-bead*5.)
rubber+=grain*2.71+pebble*1.16+fine*1.44
shade=np.clip(1.-inner*.52-.33*valley-.19*edges,.28,1.)
rgb=(rubber[:,:,None]*[.984,.997,1.022]+dust[:,:,None]*[43,36,27])*shade[:,:,None]
rough=np.where(tread,.715+.08*valley-.092*wear,.712-.083*ribs)
rough=np.clip(rough+.093*dust+.096*edges+.036*grain+.024*pebble,.51,.93)
save(np.dstack([rgb,rough*255]),'Surface')
# DirectX tangent normal; positive V follows the atlas rows into the wheel.
height=1.47*ribs-1.46*inner-1.08*edges-.147*marks+.021*grain+.059*fine+.055*pebble
dy,dx=np.gradient(height)
dx[:,0]=dx[:,-1]=(height[:,1]-height[:,-2])*.5
n=np.stack([-dx,-dy*1.15,np.ones_like(dx)],axis=-1)
n/=np.linalg.norm(n,axis=2,keepdims=True)
save((n+1)*127.5,'SurfaceN')
