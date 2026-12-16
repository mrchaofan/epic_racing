"""Generate lens, reflector and prism masks for M_JDE46Finish, in local lamp UVs."""
from pathlib import Path
from math import tau
import numpy as np
from PIL import Image

root = Path(__file__).resolve().parents[1]/'Data'/'CarArt'


def bell(x, width):
    return np.exp(-(x/width)**2)


def edge(x, width):
    t = np.clip(x/width, 0., 1.)
    return t*t*(3.-2.*t)


def write(name, channels):
    src = np.stack(np.broadcast_arrays(*channels), axis=-1)
    assert src.ndim == 3 and src.shape[-1] == 3 and np.isfinite(src).all()
    Image.fromarray(np.uint8(np.clip(src*255.+.5, 0., 255.))).save(root/('T_JDBeam'+name+'.png'))


def optic(name, albedo, rough, emission, height):
    # Match the mask and BC5 normal layout used by the existing E46 finish.
    write(name, (albedo, rough, emission))
    dy, dx = np.gradient(height)
    scale = .5/np.sqrt(1+dx*dx+dy*dy)
    write(name+'N', (.5-dx*scale, .5-dy*scale, .5+scale))


def axes(width):
    v, u = np.indices((512, width))+.5
    return 2.*u/width-1., 1.-2.*v/512.


def focus(x, z):
    # Bright xenon arc within a broader scattering lobe, a weak reflected
    # streak along the shutter, and a much lower outer halo. No constant disk.
    d = np.hypot(x, z+.052)
    arc = bell(x,.207)*bell(z+.048+.12*x*x,.096)
    scatter = bell(d,.331)
    flare = bell(z+.08+.08*x*x,.034)*bell(x,.655)
    return .76*arc + .184*scatter + .083*flare + .038*bell(d,.56)


def projector():
    x,z = axes(512)
    lens = np.asarray(Image.open(root/'T_JDOpticLens.png').convert('RGB'),float)/255.
    r = np.hypot(x,z)
    # Reuse the dark projector's exact albedo, roughness and normal map.
    # Replacing the mask no longer changes the reflected light at twilight.
    emission = focus(x,z) + .065*bell(r-.54,.043)*(.65-.47*z)
    write('Projector', (lens[...,0], lens[...,1], emission*edge(.79-r,.16)))


def round_lamp():
    x,z = axes(512)
    r = np.hypot(x,z)
    a = np.arctan2(z,x)
    flutes = np.cos(41*tau*x + .068*np.sin(8*z))
    swept = a*28/tau + .14*r
    faceted = 2*((swept+.5)%1.-.5)
    steps = np.cos(tau*(r*12.3 + .12*faceted))
    cup = edge(.883-r,.048)
    chrome = bell(r-.924,.022) + .72*bell(r-.844,.012)
    shield = bell(z+.11,.054)*edge(.28-np.abs(x),.052)
    polar = .48+.17*faceted+.077*steps-.13*z+.084*np.cos(4*a)
    albedo = .076+.66*chrome + cup*(polar+.072*flutes-.29*shield)
    rough = .42+.17*flutes*cup+.14*faceted*cup-.11*chrome
    emission = (focus(x,z)*(.9+.09*flutes) + .038*(1.+faceted)*bell(r-.49,.16))*cup
    relief = cup*(.295*flutes + .22*steps + .64*faceted) + chrome*.94 - shield
    optic('Round',albedo,rough,emission,relief)


def compound(name, modern):
    x,z = axes(1024)
    # Facing the vehicle, UV increases outboard on either side.
    k = 2.18 if modern else 1.69
    px = (x-.095)*k
    pz = z+.012 if modern else z+.09
    r = np.hypot(px,pz)
    a = np.arctan2(pz,px)
    basin = edge(.935-np.maximum(np.abs(x),np.abs(z)),.077)
    gutter = np.cos(tau*(x*42.+.09*z*z))
    pad = edge(.72-r,.104)
    bevel = bell(r-.744,.043)+.63*bell(r-.835,.017)
    facet = np.cos(22*a+.65*r)
    cage = np.cos(8*tau*r+.19*facet)
    reflector = .35+.112*facet+.086*cage-.145*z
    albedo = .089+.06*gutter+.043*np.sin(15*z)
    if modern:
        albedo = albedo*.67 + pad*(.124+.053*facet+.087*cage)+.59*bevel
        albedo += .233*bell(r-.47,.024)*(.75-.29*pz)
    else:
        albedo += pad*(reflector+.034*gutter)+.51*bevel
    # The inboard secondary bowl is unlit and catches only reflections.
    qx, qz = (x+.608)*3.22,z*1.48+.06
    qr = np.hypot(qx,qz)
    qa = np.arctan2(qz,qx)
    secondary = edge(.865-qr,.079)
    second = secondary*(.31-.099*qz+.097*np.cos(22*qa)+.067*np.cos(qr*38.))
    second += .46*bell(qr-.89,.053)
    # A narrow fluted rib follows the lower return of the housing.
    rib = bell(z+.646-.31*x*x,.053)*edge(.9-np.abs(x),.12)*(1.-pad)
    prism = np.cos(8*tau*x+2.*z)*np.cos(28*tau*x)
    albedo += second+.16*rib*(1.+prism)
    albedo = .062 + basin*albedo
    rough = .61-.166*(secondary+pad)-.103*bevel+.074*gutter
    emission = pad*(focus(px*.87,pz*.92)*(.95+.047*gutter)+.028*bell(r-.536,.036))
    emission += (.062 if modern else .015)*rib*(.7+.23*prism)
    relief = .258*gutter+.37*bevel+.84*cage*pad+.48*facet*pad+.75*second+.53*rib*prism
    optic(name,albedo,rough,emission,basin*relief)


if __name__=='__main__':
    projector()
    round_lamp()
    compound('Halogen',False)
    compound('BiLens',True)
    print('JD optical masks and reflector normals ready')
