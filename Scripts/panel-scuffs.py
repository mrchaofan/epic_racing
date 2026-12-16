"""Generate tileable dry clear-coat scuffs, primer cuts, and exposed edges.
R = sanded paint, G = abrasion through pigment, B = thin bright metal."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter
import numpy as np

rng = np.random.default_rng(36431)
size = 1024
scale = 2
side = size * scale
base = Path(__file__).resolve().parents[1] / 'Data' / 'CarArt'


def haze(width, height):
    f = np.fft.fftfreq(size) * size
    band = np.exp(-((f / width)**2 + (f[:, None] / height)**2))
    field = np.fft.ifft2(np.fft.fft2(rng.standard_normal((size, size))) * band).real
    return field / field.std()


# The three material layers follow the same paths. Thin cuts interrupt a
# broad contact patch, tapering and sometimes exposing a raised metal edge.
layers = [Image.new('L', (side, side)) for _ in range(3)]
pens = list(map(ImageDraw.Draw, layers))
for _ in range(39):
    y, x = rng.uniform(0, side, 2)
    slope = rng.uniform(-.077, .053)
    length = rng.uniform(127, 1082)
    count = rng.integers(7, 24)
    tilt = rng.uniform(-3., 5.)
    for i in range(count):
        w = rng.uniform(.65, 6.4)
        y0 = y + rng.normal(0, 26)
        x0 = x + rng.normal(0, 133)
        l = length * rng.uniform(.14, 1.)
        cut = rng.uniform(0, 1)
        xs = np.linspace(0, l, 18)
        ys = y0 + xs*slope + tilt*np.sin(3*xs/length) + rng.normal(0, .56, len(xs))
        for a in (-side, 0, side):
            if x0+a > side or x0+a+l < 0:
                continue
            for b in (-side, 0, side):
                if min(ys)+b > side or max(ys)+b < 0:
                    continue
                path = list(zip(xs+x0+a, ys+b))
                pens[0].line(path, fill=242, width=int(2.7*w))
                if cut > .38:
                    pens[1].line(path[1:-1], fill=249, width=max(1, int(w)))
                if cut > .69:
                    pens[2].line([(u,v-.45*w) for u,v in path[3:-3]], fill=255, width=max(1, int(.59*w)))

def sample(img, radius):
    return np.asarray(img.filter(ImageFilter.GaussianBlur(radius)).resize(
        (size,size),Image.Resampling.LANCZOS),dtype='f') / 255

patches = .66 + .24*haze(12, 30) + .12*haze(49, 206) + .08*rng.standard_normal((size,size))
cuts = sample(layers[1], .3)
metal = sample(layers[2], .12)
haze_layer = sample(layers[0], 1.6)*.63 + sample(layers[0], 14.)*.52
rgb = np.stack([haze_layer, cuts, metal], axis=-1) * np.clip(patches[...,None],.1,1.) * 1.29
Image.fromarray(np.uint8(np.clip(rgb*255+.5,0,255))).save(base/'T_JDPanelScuff.png')
