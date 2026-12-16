"""Sanlitun surfacing in world metres. Regenerate with NumPy and Pillow."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter
import numpy as np

OUT = Path(__file__).resolve().parents[1] / 'Data' / 'RoadTextures'
RNG = np.random.default_rng(637841)
W, H = 1024, 4096
# Same projection in road-materials.py. Positive Y is south.
X0, Y0, SCALE = -32, -228, 16
X = X0 + (np.arange(W, dtype='f')[None,:] + .5) / SCALE
Y = Y0 + (np.arange(H, dtype='f')[:,None] + .5) / SCALE


def save(name, *channels):
    packed = np.clip(np.stack(channels, axis=-1), 0, 1)
    Image.fromarray(np.rint(packed * 255).astype('uint8')).save(OUT / f'T_JD{name}.png')


def noise(nx, ny, size=(W, H), periodic=False):
    raw = RNG.standard_normal((ny, nx)).astype('f')
    if periodic:
        raw = np.pad(raw, 2, mode='wrap')
        w, h = size
        x, y = 2*w//nx, 2*h//ny
        size = w+2*x, h+2*y
    data = Image.fromarray(raw).resize(size, Image.Resampling.BICUBIC)
    if periodic:
        data = data.crop((x, y, w+x, h+y))
    return np.asarray(data)


def falloff(d, radius):
    return np.exp(-np.square(d / radius))


def ramp(d, length):
    a = np.clip(d/length, 0, 1)
    return a*a*(3-2*a)


def rubber():
    # Sweep two 215 mm tyre bands along a shared quadratic centreline.
    marks = np.zeros((H, W), dtype='f')
    def tracks(a, b, c, opacity):
        t = np.linspace(0, 1, 720)[:,None]
        u = 1-t
        centre = u*u*a + 2*u*t*b + t*t*c
        tangent = np.gradient(centre, axis=0)
        normal = tangent[:,::-1] * [-1,1] / np.linalg.norm(tangent, axis=1)[:,None]
        for side in [-.77,.77]:
            alpha = (np.sin(np.pi*t)**.65)[:,0] * opacity * RNG.uniform(.75, 1.)
            for offset, mix in [(-.086,.80),(-.047,.94),(.012,.58),(.059,.89),(.10,.56)]:
                x,y = ((centre + normal*(side+offset) - [X0,Y0])*SCALE).astype(int).T
                np.maximum.at(marks, (y,x), alpha*mix)
    tracks((-8.,8.), (-.3,5.8), (.85,-11.5), .6)
    tracks((-8.,-2.), (3.,-.1), (4.,-13.), .4)
    tracks((-.35,5.), (-.45,-3.), (.85,-17.), .36)
    tracks((1.85,-31.), (2.04,-40.), (2.4,-52.), .25)
    for cross in (-114, -220):
        tracks((2.35,cross+29), (2.32,cross+18), (2.56,cross+14), .53)
        tracks((2.39,cross+14), (2.2,cross+2.), (15.,cross+1.84), .4)
        tracks((-2.5,cross-7), (-2.27,cross+4.), (-13.,cross+4.), .25)
    for side in [-1,1]:
        for i in ((-8, 0, 8) if side < 0 else (-8, 4)):
            direction = RNG.choice([-1.,1.])
            tracks((side*RNG.uniform(3.,6.),i+direction*RNG.uniform(8.,13.)),
                   (side*RNG.uniform(4.,9.),i), (side*15.,i+RNG.uniform(-.3,.3)),
                   RNG.uniform(.11,.28))
    return np.asarray(Image.fromarray((marks*255).astype('uint8')).filter(ImageFilter.GaussianBlur(.54))) / 255.


def roadworks():
    field = Image.new('L', (W, H))
    draw = ImageDraw.Draw(field)
    def pixel(x,y):
        return round((x-X0)*SCALE), round((y-Y0)*SCALE)
    def seam(a,b,strength):
        # Recursive edge displacement keeps a hand-sealed joint slightly uneven.
        def trace(p,q):
            d = q-p
            length = np.linalg.norm(d)
            if length < .13:
                return [pixel(*p)]
            mid = (p+q)*.5 + d[::-1]*[-1,1] * RNG.uniform(-.083,.083)
            return trace(p,mid)+trace(mid,q)
        draw.line(trace(np.array(a),np.array(b))+[pixel(*b)], fill=strength)
    for a,b in [((-4.4,-.16),(-2.7,.61)), ((-2.7,.61),(-.3,.75)),
                ((-4.4,-.16),(-5.31,-3.74)), ((-2.7,.61),(-3.25,3.42)),
                ((-3.25,3.42),(-4.33,5.5)), ((.73,-4.57),(4.81,-5.6)),
                ((1.82,-4.86),(1.2,-7.77)), ((-4.72,-29.),(1.94,-29.4)),
                ((-1.5,-43.),(-1.19,-54.)), ((.04,-82.),(4.95,-81.46)),
                ((-2.85,-152.),(-2.8,-159.)), ((-.55,-182.),(4.2,-183.))]:
        seam(a,b,int(RNG.integers(88,194)))
    # Service cuts and resurfaced aprons around the iron covers in City::road.
    for x, y, w, h in [(-2.1,-51.6,1.4,2.84),(-2.1,-155.,1.52,2.2),
                       (4.17,-8.6,2.84,1.2),(-8.3,3.2,1.4,3.82),
                       (1.4,-39.1,5.21,.64),(-3.,-93.4,1.7,2.8),(3.31,-164.,1.3,4.49)]:
        draw.rounded_rectangle((pixel(x-w/2,y-h/2),pixel(x+w/2,y+h/2)), radius=2,
                               fill=int(RNG.integers(53,107)), outline=158)
    for sign in [-1,1]:
        for y in (-8,-4,0,4,8):
            for _ in range(11):
                dx,dy = RNG.normal(0,[.29,.23])
                x = sign*14.82+dx
                r = RNG.uniform(.03,.19)
                draw.ellipse((pixel(x-r,y+dy-r), pixel(x+r,y+dy+r)), fill=int(RNG.integers(32,154)))
    return np.asarray(field.filter(ImageFilter.GaussianBlur(.4))) / 255.


def site():
    # R: exposed binders, sealant and rubber. G: warm aggregate and dust.
    # B: polish on frequently driven surfaces, including road paint.
    flecks = noise(702, 2990)
    cloud = noise(115, 352)
    variation = np.clip(1 + .19*cloud + .21*flecks, .35, 1.4)
    street = ramp(-Y-16, 15)
    drift = .07*np.sin(Y*.33) + .08*np.sin(Y*.18+1)
    line = np.abs(np.abs(X+drift)-2.34)-.78
    polish = (.38*falloff(line,.33) + .26*falloff(line,.69))*street
    grit = (.33*falloff(X,.73) + .18*falloff(line-.93,.56))*street
    silt = np.zeros_like(polish)
    for cross in (-114,-220):
        distance = Y-cross
        horizontal = np.abs(np.abs(distance)-3.75)-1.82
        polish += .25*falloff(np.abs(horizontal)-.78,.39)
        grit *= ramp(np.abs(distance)-7., 6)
        polish += .29*falloff(line,.57)*falloff(np.abs(distance)-13,7.3)
    # Dust and runoff break at the cross streets. Drains follow City::boulevard.
    for start, end in ((-94,-37),(-205,-131)):
        verge = ramp(Y-start+8,4)*ramp(end-Y+8,4)
        offset = np.abs(X)-4.8
        grit += (.31*falloff(offset,.56)+.26*falloff(offset+.12,.22))*verge
        silt += .41*falloff(offset-.32,.23)*verge
        for y in range(start+4, end-4, 21):
            silt += .58*falloff(offset,.36)*falloff(Y-y,1.31)
    for y in range(-8,10,4):
        polish += .23*falloff(np.abs(Y-y)-.78,.32)*falloff(np.abs(X)-12.4,3.1)
    # Repeated arrivals fan out into the parking area and fade toward the kerbs.
    polish += .21*falloff(np.abs(X+.73*np.sin(Y*.22))-.78,.48)*falloff(Y+1.4,12)
    tire = rubber()
    repairs = roadworks()
    fade = ramp(31-np.abs(X), 6)*ramp(Y-Y0-1, 5)*ramp(27-Y,5)
    abrasion = np.clip(polish*(1+.14*noise(161,47)+.12*cloud),0,1)
    save('SanlitunRoad',
         fade*((tire+repairs+silt)*variation + .39*abrasion),
         fade*grit*variation, fade*(abrasion+.67*tire+.43*repairs))


def paint():
    # Tileable 4 m patch of worn thermoplastic. R: residual coverage.
    # G: exposed glass-bead density, B: scattered worn patches.
    coarse, chips, fine, grain = [noise(n,n,(1024,1024),True) for n in (8,48,256,1024)]
    loss = ramp(.63*fine + .61*grain + .43*chips + .25*coarse - .94, .87)
    coverage = (1-loss)*(.86+.061*grain+.07*chips+.035*coarse)
    save('PaintPits', coverage, .47+.19*fine+.14*grain, ramp(.58*coarse+.54*chips-.12,1.22))


if __name__ == '__main__':
    site()
    paint()
