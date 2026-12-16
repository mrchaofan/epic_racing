"""Render worn fictional registrations for the fleet without Unreal."""
from pathlib import Path
import re

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parents[1]
DEST = ROOT / "Data/CarArt"
PATROL_DEST = ROOT / "Data/Patrol"
CODES = ("JD 046D", "BR 034K", "CP 093T", "DR 007F", "ES 080T", "FN 001X",
         "AM X518", "BU 067G", "CR 008V", "DF K809", "ED 707H", "FL 111S")
PATROL_CODES = ("PT 0268", "PT 0516")
# Rear mounting dimensions in centimetres compensate for UV stretch on screws.
MOUNTS = ((50.,13.9),(40.5,12.),(46.11,10.61),(39.11,11.11),(30.11,9.61),
          (36.11,10.11),(38.11,11.91),(34.11,9.11),(47.11,11.11),
          (44.11,12.11),(37.11,11.11),(40.11,8.61))
PATROL_MOUNT = MOUNTS[9]
W, H = 1024, 256
Y, X = np.indices((H, W), dtype=np.float32)
SCALE = 4
FONT = ImageFont.truetype("/System/Library/Fonts/Supplemental/DIN Alternate Bold.ttf", 182*SCALE)


def name(index):
    return "T_JD" + (("Registration", "Rival")[index] if index < 2 else "Plate%02d" % index)


def print_mask(code):
    assert re.fullmatch(r"[A-Z]{2} [A-Z0-9]{4}", code), code
    plate = Image.new("L", (W*SCALE, H*SCALE))
    draw = ImageDraw.Draw(plate)
    centers = (177, 302, 472, 597, 722, 847)
    for x, glyph in zip(centers, code.replace(" ", "")):
        left, top, right, bottom = draw.textbbox((0, 0), glyph, font=FONT)
        draw.text((x*SCALE-(left+right)/2, 127*SCALE-(top+bottom)/2),
                  glyph, font=FONT, fill=255)
    return plate.resize((W, H), Image.Resampling.LANCZOS).filter(ImageFilter.GaussianBlur(1.1))


def field(rng, width, height):
    """Soft variations for weathering at the scale of the whole plate."""
    pixels = rng.integers(0, 256, size=(height, width), dtype=np.uint8)
    return np.asarray(Image.fromarray(pixels).resize((W, H), Image.Resampling.BICUBIC),
                      dtype=np.float32) / 255.


def steel_screw(a, x, y, angle, aspect):
    """Painted steel washer and recessed drive underneath a light dust pass."""
    u, v = (X-x)*aspect, Y-y
    r = np.hypot(u, v)

    def radial(radius):
        return np.clip(radius+.55-r, 0, 1)

    def cover(gray, amount):
        a[:] += (np.asarray(gray)[..., None]-a)*amount[..., None]

    shade = np.clip(1.-(np.hypot(u-1.3,v-2.1)-8.)/4.,0,1)
    cover(115., .45*shade)
    rim = (u*.58+v*.82)/np.maximum(r,.01)
    cover(np.clip(147.-83.*rim,54.,224.), radial(9.9))
    nz = np.sqrt(np.maximum(0.,1.-(r/8.)**2))
    light = np.maximum(0.,(-.43*u-.57*v)/8.+.7*nz)
    cover(np.clip(92.+108.*light,70.,236.), radial(8.1))
    p = np.abs(u*np.cos(angle)+v*np.sin(angle))
    q = np.abs(v*np.cos(angle)-u*np.sin(angle))
    slot = np.maximum(np.minimum(p,q)-.82,np.maximum(p,q)-3.65)
    cover(76., np.clip(.55-slot,0,1))


def render(code, mount, seed):
    rng = np.random.default_rng(seed)
    grain = rng.normal(0, 1, (H, W)).astype(np.float32)
    cloud = field(rng, 12, 5)
    flecks = np.maximum(0., grain-1.55)
    edge = np.minimum.reduce([X, Y, W-1-X, H-1-Y])
    lip = 11.*np.exp(-((edge-4.)/1.4)**2)-58.*np.exp(-edge/2.15)
    seal = 24.*np.exp(-((edge-11.)/1.65)**2)
    enamel = (228.+2.3*grain+5.*(cloud-.5)+lip-seal)[..., None] + (2., 1., -3.)
    glyph = np.asarray(print_mask(code), dtype=np.float32)[..., None] / 255.
    fade = (104.+18.*cloud+2.*grain+4.*flecks+4.*(Y/H))[..., None]
    pixels = enamel + (fade + (1., 1., -.5) - enamel)*glyph
    width, height = mount
    for i, (x, y) in enumerate(((103,40), (921,40), (103,216), (921,216))):
        steel_screw(pixels, x, y, seed*.21+i*1.05, width/(4.*height))
    # Road silt settles mainly against the lower rim and occasionally breaks up the print.
    dirt = field(rng, 29, 12)
    silt = ((Y/(H-1))**2.8)*(.085+.23*cloud**2) + .011*dirt + .021*flecks
    pixels += ((166.,151.,130.)-pixels)*np.clip(silt, 0., .34)[..., None]
    rgb = np.clip(pixels, 0, 255).astype(np.uint8)
    solid = glyph[..., 0] > .96
    assert 105 <= np.mean(rgb[..., 0][solid]) <= 142, code
    assert np.count_nonzero(rgb[..., 0]>187) > W*H*.65, code
    return Image.fromarray(rgb)


def generate(dest=DEST):
    dest.mkdir(parents=True, exist_ok=True)
    for index, (code, mount) in enumerate(zip(CODES, MOUNTS)):
        render(code, mount, 46+index).save(dest/(name(index)+".png"))
        print(f"{name(index)} {code}  {W}x{H}")


def generate_patrol(dest=PATROL_DEST):
    dest.mkdir(parents=True, exist_ok=True)
    for unit, code in enumerate(PATROL_CODES, 1):
        label = f"T_JDPatrolPlate{unit}"
        render(code, PATROL_MOUNT, 268+unit).save(dest/(label+".png"))
        print(f"{label} {code}  {W}x{H}")


def proof(dest=DEST, patrol_dest=PATROL_DEST):
    """Flat swatches at rear panel aspect ratios, in garage and patrol order."""
    canvas = Image.new("RGB", (1096, 1360), (35,36,39))
    plates = [(dest/(name(i)+".png"), mount) for i, mount in enumerate(MOUNTS)]
    plates += [(patrol_dest/f"T_JDPatrolPlate{unit}.png", PATROL_MOUNT) for unit in range(1, 3)]
    for index, (path, (width, height)) in enumerate(plates):
        size = (512, round(512*height/width))
        with Image.open(path) as image:
            swatch = image.resize(size, Image.Resampling.LANCZOS)
        canvas.paste(swatch, (24+536*(index%2), 104+192*(index//2)-size[1]//2))
    return canvas


if __name__ == "__main__":
    generate()
    generate_patrol()
    proof().save(ROOT/"Docs/Plates.png")
