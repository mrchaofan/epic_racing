"""Source masks for the E46 optics and the fleet's dry road film."""
from pathlib import Path
import numpy as np
from PIL import Image

base = Path(__file__).resolve().parents[1] / 'Data' / 'CarArt'
base.mkdir(exist_ok=True, parents=True)
rng = np.random.default_rng(461406)
tau = 2*np.pi

def save(name, r, g, b):
    rgb = np.stack(np.broadcast_arrays(r,g,b),axis=-1)
    Image.fromarray(np.uint8(np.clip(rgb*255+.5,0,255))).save(base/f'T_JD{name}.png')

def optic(name, albedo, roughness, light, surface):
    # The mask layout is shared with M_JDE46Finish. Surface normals add
    # optical tooling only. Major curvatures are in the imported geometry.
    save('Optic'+name,albedo,roughness,light)
    dx,dy = [np.roll(surface,1,i)-np.roll(surface,-1,i) for i in (1,0)]
    n = .5 / np.sqrt(1+dx*dx+dy*dy)
    save('Optic'+name+'N',.5+dx*n,.5+dy*n,.5+n)

def bell(x, sigma):
    return np.exp(-(x/sigma)**2)

v,u = (np.indices((512,512))+.5)/512.
x,z = (u-.5)*2,(.5-v)*2
r = np.hypot(x,z)
angle = np.arctan2(z,x)
# The concave high beam and fog reflector have pressed, faceted metal
# surfaces. Constant-radius machining marks fade toward the socket.
facet = (angle*24/tau+.5)%1.-.5
band = np.sin(tau*(r*10.8-.19*facet))
flute = np.cos(tau*facet)
edge = np.clip((1.-r)*7,0,1)
socket = np.clip((r-.135)*8,0,1)
basecoat = (.62+.14*flute+.085*band+.08*np.sin(6*angle))*(.42+.58*socket)
optic('Bowl',basecoat*(.47+.53*edge),.47+.29*facet-.088*band,0.,.94*flute+.42*band)

# Convex dipped-beam lens. A fine cutoff and muted caustic sit inside
# the dark shutter. Specular glints come from the live reflection capture.
pulse = bell(z+.105+.13*x*x,.069)*bell(x,.405)
rim = bell(r-.577,.048)*(.47-.43*z)
bevel = bell(r-.695,.041)
flutes = np.cos(48*angle)*bell(r-.75,.089)
body = .129+.142*bell(r,.48)+.34*rim+.42*bevel+.075*flutes
optic('Lens',body+.205*pulse,.4+.21*bevel+.078*flutes,.53*pulse+.23*rim,
      .59*rim+.85*bevel+.28*flutes)

# Shallow vertical flutes, a single bright amber bulb behind the unlit
# indicator and a rolled upper lip following the curved outside return.
arc = u+.41*u*u+.035*v
ridge = np.cos(tau*arc*21)
line = np.cos(tau*v*56)
hot = bell(u-.445,.19)*bell(v-.465,.242)
edge = (.5+.5*bell(v-.52,.38))*(.43+.57*bell(u-.39,.465))
optic('Signal',(.422+.116*ridge+.049*line+.46*hot)*edge,
      .53-.137*ridge+.048*line, hot*.36, .68*ridge+.124*line)

# A tile measures 125 cm in body space. Soft veils collect darker silt in
# clusters, with longer runoff streaks and a finer grain between them.
size = 1024
f = np.fft.fftfreq(size)*size
def haze(width, height):
    white = rng.standard_normal((size,size))
    band = np.exp(-((f/width)**2+(f[:,None]/height)**2))
    y = np.fft.ifft2(np.fft.fft2(white)*band).real
    return y/y.std()

cloud = haze(4,6)
patches = haze(17,25)
streaks = haze(27,6)
grain = haze(153,172)
veil = np.clip(.44+.165*cloud+.112*patches+.069*streaks,0,1)
flecks = np.clip((haze(76,105)+.44*patches+.28*cloud-1.13)*.72,0,1)
silt = np.clip(flecks*(.48+.54*veil)+np.maximum(streaks-.72,0)*veil*.095,0,1)
coverage = np.clip(.19+.71*veil+.29*flecks+.042*grain,0,1)
save('PanelDust',silt,coverage,coverage)
