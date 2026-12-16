"""Build registered, linear tail optics. R substrate, G running light,
B roughness relief and A brake circuit. Dimensions are body centimetres."""
from pathlib import Path
import numpy as np
from PIL import Image
out=Path(__file__).resolve().parents[1]/'Data/CarArt'
pi=np.pi
def coords(w,h):
    return (np.arange(w,dtype='f')[None,:]+.5)/w,(np.arange(h,dtype='f')[:,None]+.5)/h
def write(name,*channels):
    data=np.stack(np.broadcast_arrays(*channels),axis=2)
    Image.fromarray(np.uint8(np.clip(data*255+.5,0,255))).save(out/('T_JDTail'+name+'.png'),compress_level=3)
def normal(name,height,gain):
    dy,dx=np.gradient(height)
    x,y=-dx*gain,-dy*gain
    z=.5/np.sqrt(x*x+y*y+1.)
    write(name+'N',.5+x*z,.5+y*z,.5+z)
def smooth(x):
    y=np.clip(x,0,1)
    return y*y*(3.-2*y)
def bell(x,w):return np.exp(-(x/w)**2)
def grid(x):return (x+.5)%1.-.5
def glass(x,z):
    a=grid(x*.82)
    b=grid(z*1.21)
    return .5+.5*np.cos((a+.28*b)*pi*2.)
def led(x,z):
    """Scalloped pocket, chrome return, diode die, and soft flux between cups."""
    a,b=grid(x),grid(z)
    r=np.hypot(a,b)
    rim=bell(r-.389,.041)
    face=smooth((.38-r)/.34)
    die=bell(r,.112)
    glint=bell(a+.183,.125)*bell(b-.202,.088)
    flange=bell(r-.445,.015)
    reflector=.106+.23*rim+.289*face+.28*die+.42*glint+.108*flange
    flux=.58*die+.28*face+.21*rim+.245*glint+.071*flange+.081
    height=.31*rim+.175*flange-1.32*face+.31*die
    return reflector,flux,height

u,v=coords(2048,1024)
x=34+44*u
z=92-22*v
# Outer red lamps turn around the rear quarter. Lamp split on the boot lid
# follows the rake of the measured edge from (48.4,71.4) to (53.1,84.8).
join=48.45+.359*(z-71.4)
arc=x+.021*np.maximum(x-56,0)**2
outer=smooth((x-join-.25)/.39)*smooth((76.1-x)/.77)
inner=smooth((join-.21-x)/.53)*smooth((x-36.-np.maximum(z-74,0)*.405)/.53)
side=smooth((x-67.45)/7.32)
row=z-.18*side-.093*np.sin((x-46.)*.167)
bank=smooth((row-74.91)/.43)*smooth((84.04-row)/.52)*outer
# The position and stop circuits illuminate separate rows of the same mould.
a,b=(arc-53.5)/1.84,(row-76.29)/2.09
silver,flux,height=led(a,b)
seam=bell(row-74.58,.089)+bell(row-83.92,.085)
strip=smooth((74.57-row)/.41)*smooth((row-71.58)/.62)*outer
inside=bell(x-44.,5.92)*bell(row-76.41,2.94)*inner
ring=bell(np.hypot((x-45.25)/4.91,(z-80.53)/1.59)-1,.089)
cut=.52+.22*np.cos(2*pi*(arc*2.7+row*3.4))+.26*np.cos(2*pi*(arc*2.7-row*3.4))
rib=.5+.5*np.cos(2*pi*row*4.6)
cup=glass(x,z)
glint=.36*cup+.25*rib+.39*cut
running=bank*(.18+.82*(bell(row-76.29,1.03)+bell(row-82.56,1.12)))
base=.061+.092*glint+.079*seam+.41*ring+bank*(silver-.066)+.213*cut*strip+.32*glint*inside
marker=running*(.19+flux)+.235*inside*(.34+.74*glint)+.029*strip*cut
brake=bank*(flux+.072+.154*bell(row-79.35,2.22))+.16*inside*(.38+.65*glint)+.047*strip*cut
relief=height*bank+.12*glint+.119*cut*strip+.23*seam+.19*ring
write('Stop',base,marker,.44+.17*glint-.12*silver,brake)
normal('Stop',relief,2.92)

# The reversing lens is the narrow strip on the boot, not the large upper
# clear indicator. A rectangular Fresnel cup sits behind a cross-fluted lens.
a,b=grid(arc*1.72),grid(z*1.94)
facet=.5+.5*np.cos((a+.132*b)*pi*2)
edge=bell(b+.279,.076)
fibre=bell(a-.214,.119)*bell(b+.148,.139)
reverse=bell(x-45.24,3.44)*bell(z-80.53,.82)
indicator=bell(x-61.95,7.96)*bell(z-87.34,3.51)
base=.077+.228*facet+.149*fibre+.12*edge+.179*indicator+.208*reverse
shine=(.096+.22*facet+.24*edge+.62*reverse)*smooth((83.-z)*1.8)
write('Clear',base,shine,.56-.19*facet+.16*b,shine)
normal('Clear',facet+.4*edge+.52*fibre,2.32)

# Circular R35 outer stops, registered to the original lamp centres. The
# centre remains a dark reflector even when the brake circuit comes on.
u,v=coords(1024,1024)
x,y=u-.5,.5-v
r=np.hypot(x,y)
angle=np.arctan2(y,x+1.e-9)/(2*pi)
band=smooth((r-.224)/.052)*smooth((.482-r)/.047)
chrome=bell(r-.454,.011)+bell(r-.246,.011)
silver,flux,relief=led(angle*28,(r-.356)/.224)
ring=.22*chrome+silver*band
write('Ring',.089+ring,band*(.234+flux*.79),.51-.24*silver,band*(.31+.83*flux))
normal('Ring',relief*band+.16*chrome,2.15)

# Periodic metric grid for the rest of the fleet. The UV pitch stays the
# same across car widths, including narrow running strips.
u,v=coords(1024,512)
silver,flux,relief=led(u*12,v*8)
stripe=.5+.5*np.cos(2*pi*v*24)
write('Fleet',.085+silver+.036*stripe,.71*flux+.09*stripe,.5-.14*silver,.16+.85*flux)
normal('Fleet',relief+.091*stripe,2.52)

# Fine, transparent moulded cover. Low-contrast bands and an optical return
# are independent of the deep reflector pattern below.
flute=.5+.5*np.cos(2*pi*(u*54+.11*np.sin(v*14*pi)))
h=.5+.5*np.cos(2*pi*v*34)
ridge=bell(grid(v*7),.085)
write('Skin',.13+.47*flute+.22*h+.18*ridge,.21+.43*ridge+.16*flute+.2*h,.25+.47*flute*h)
