"""Procedural material sources for the E46. Run with Python 3, Pillow and NumPy."""
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFont

target = Path(__file__).resolve().parents[1] / 'Data/CarArt'
target.mkdir(parents=True, exist_ok=True)
rng = np.random.default_rng(154603)
tau = np.pi * 2

def save(name, *channels):
    data = np.stack(np.broadcast_arrays(*channels), axis=-1)
    Image.fromarray(np.uint8(np.rint(np.clip(data, 0., 1.) * 255.))).save(target / ('T_JDE46' + name + '.png'))

def normal(name, height, gain):
    a, b = [(np.roll(height, 1, dim) - np.roll(height, -1, dim)) * gain for dim in (1, 0)]
    length = np.sqrt(a*a + b*b + 1)
    save(name+'N', a / length * .5 + .5, b / length * .5 + .5, .5 + .5 / length)

def field(y, x, bands):
    # Periodic low-frequency variations. Texture phase stays fixed on the body.
    out = np.zeros_like(y, dtype=float)
    for i, (width, level) in enumerate(bands):
        for j in range(7):
            k, m = rng.integers(-width, width + 1, 2)
            out += level * np.cos(tau * (k*x + m*y + rng.random())) * .535
    return out

# All surface maps use R for linear reflectance, G for roughness variation,
# B for relative lamp intensity. Do not gamma-convert them on import.
v, u = (np.indices((512,512)) + .5) / 512
grain = rng.normal(0., 1., u.shape)
peel = field(v, u, [(14, .4), (48, .25), (99, .15)])
chips = rng.random(u.shape)**22
save('Paint', .905 + .038*grain + .085*chips + .012*peel, .5 - .127*grain + .085*peel, 0.)
normal('Paint', peel + .044*grain, .38)

# The ridged amber indicator is lit by the chrome cup behind the prism.
a, b = u*24 % 1-.5, v*16 % 1-.5
glint = np.exp(-22*((a+.18)**2 + (b+.12)**2))
flute = np.cos(tau*a)*.5+.5
save('Prism', .23 + .28*flute + .26*np.cos(b*np.pi) + .19*glint,
     .48 + .16*a + .14*b, .26 + .58*glint)
normal('Prism', flute + glint, .73)

# Project across the actual rear lamp at |Y|=34..78 cm and Z=92..70 cm.
# Reflector cell size shrinks around the quarter panel to follow the lens curve.
v, u = (np.indices((512,1024)) + .5) / np.array([512,1024])[:,None,None]
x, z = u*44 + 34, 92 - v*22
arc = x + .025*np.maximum(0, x-56)**2
def bell(x, z, w, h):
    return np.exp(-((x/w)**2 + (z/h)**2))
def rows(a, b):
    return (a+.5)%1-.5, (b+.5)%1-.5
a,b = rows(arc/1.38, (z-73.2)/1.72)
dots = bell(a,b,.225,.229)
cups = np.maximum(0, 1 - (a*a+b*b)*4)
edge = np.exp(-((np.hypot(a,b)-.36)/.049)**2)
foot = np.clip((z-71.33)*1.2,0,1)
shoulder = np.clip((84.62-z)*1.36,0,1)
field_stop = shoulder * foot * np.clip((76.-x)*.6,0,1)
cluster = bell(x-60.,z-78.,11.3,5.6) + .46*bell(x-44.,z-76.,4.7,3.6)
rib = np.cos(tau*z*4.)
base = .142 + .235*cups + .295*dots + .108*edge + .031*rib
save('Stop', base*(.63 + .56*cluster)*(.48+.52*field_stop), .48 + .13*rib, (.1+.86*dots+.32*cups)*field_stop*(.57+.57*cluster))
normal('Stop', cups+edge*.35+.13*rib,.43)
a,b = rows(arc*1.5, z*1.76)
core = bell(x-62.,z-88.,3.2,1.95) + bell(x-45.2,z-80.5,2.6,1.25)
bright = bell(a-.04,b-.19,.35,.21)
flute = .5+.5*np.cos(tau*(a+b*.17))
save('Clear', (.085 + .127*flute + .235*bright + .13*core + .071*np.cos(tau*z*1.7))*(.92+.15*core),
     .48 + .21*a, (.31+.69*core)*(.46+.61*flute))
normal('Clear', bright + .36*flute, .54)

# Annular machining marks on the rotating steel disc.
r = np.hypot(u-.5, v-.5)
v, u = (np.indices((512,512)) + .5) / 512
r = np.hypot(u-.5, v-.5)
scuff = rng.normal(0, .7, 800)[np.int32(793*r)]
score = np.sin(124*tau*r+.42) + .6*np.cos(29*tau*r)
save('Disc', .64 + .107*scuff + .065*score, .48 + .084*scuff - .09*score, 0.)
normal('Disc', .4*scuff + score, .18)

# The shoulder UV is measured from the rim outwards. The existing fleet's text
# faced inwards and read backwards on one side of the car.
size = (2048,256)
bump = Image.new('L', size, 95)
draw = ImageDraw.Draw(bump)
def font(face, size):
    return ImageFont.truetype('/System/Library/Fonts/Supplemental/'+face+'.ttf',size)
for y in (6,14,31,198,203,213):
    draw.line((0,y,2048,y),180,2)
for x in range(-16,2048,16):
    draw.line((x,217,x+11,255),154,2)
for j,text in enumerate(('JINGDRIVE','265/35 ZR19','SPORT   R','RADIAL   98Y')):
    x = 256+512*j
    draw.text((x,129), text, 181, font=font('Arial Narrow Bold Italic',76), anchor='mm', stroke_width=2)
    draw.text((x,65), 'HIGH PERFORMANCE    •    TUBELESS    •    046', 168, font=font('Arial Narrow Bold',18), anchor='mm')
height = np.array(bump.transpose(Image.Transpose.FLIP_TOP_BOTTOM)) / 255.
noise = rng.normal(0., 1., height.shape)
save('Rubber', .29 + height*.44 + .031*noise, .51+.033*noise, 0.)
normal('Rubber', height + .012*noise, 1.7)
