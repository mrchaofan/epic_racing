"""Resize the original app icon for Windows and Unreal's Mac build paths."""

import json
import struct
import tempfile
from pathlib import Path

from PIL import Image, ImageDraw, ImageOps


BUILD = Path(__file__).resolve().parents[1] / 'Build'
WINDOWS_SIZES = (16, 24, 32, 48, 64, 128, 256)
MAC_CANVAS = 1024
MAC_ICON_SIZE = 824
MAC_CORNER_RADIUS = 184
# PNG-backed ICNS type codes in 1×, 2× order for each point size.
ICNS_TYPES = {
    16: (b'icp4', b'ic11'),
    32: (b'icp5', b'ic12'),
    128: (b'ic07', b'ic13'),
    256: (b'ic08', b'ic14'),
    512: (b'ic09', b'ic10'),
}


def mac_master(source):
    artwork = source.convert('RGBA')
    bounds = artwork.getchannel('A').point(lambda alpha: 255 if alpha >= 32 else 0).getbbox()
    if bounds is None:
        raise ValueError('The icon source is transparent')
    artwork = ImageOps.contain(artwork.crop(bounds), (MAC_ICON_SIZE, MAC_ICON_SIZE), Image.Resampling.LANCZOS)
    master = Image.new('RGBA', (MAC_CANVAS, MAC_CANVAS), '#08180e')
    master.alpha_composite(artwork, ((MAC_CANVAS - artwork.width) // 2, (MAC_CANVAS - artwork.height) // 2))

    # Fill the standard macOS silhouette so Icon Services displays the art
    # at full icon size. The outer canvas stays transparent.
    samples = 4
    margin = (MAC_CANVAS - MAC_ICON_SIZE) // 2
    mask = Image.new('L', (MAC_CANVAS * samples, MAC_CANVAS * samples))
    ImageDraw.Draw(mask).rounded_rectangle(
        (margin * samples, margin * samples, (MAC_CANVAS - margin) * samples - 1,
         (MAC_CANVAS - margin) * samples - 1),
        radius=MAC_CORNER_RADIUS * samples, fill=255,
    )
    master.putalpha(mask.resize(master.size, Image.Resampling.LANCZOS))
    return master


with Image.open(BUILD / 'ApplicationIcon.png') as source:
    if source.width != source.height:
        raise ValueError('The icon source must be square')
    frames = [source.resize((size, size), Image.Resampling.LANCZOS).convert('RGBA') for size in WINDOWS_SIZES]
    master = mac_master(source)

pixel_sizes = {size * scale for size in ICNS_TYPES for scale in (1, 2)}
icons = {size: master.resize((size, size), Image.Resampling.LANCZOS) for size in pixel_sizes}

windows_dir = BUILD / 'Windows'
windows_dir.mkdir(parents=True, exist_ok=True)
frames[-1].save(windows_dir / 'Application.ico', sizes=[frame.size for frame in frames], append_images=frames[:-1])

mac_dir = BUILD / 'Mac'
catalog = mac_dir / 'Resources' / 'Assets.xcassets'
appicon = catalog / 'AppIcon.appiconset'
appicon.mkdir(parents=True, exist_ok=True)
info = {'author': 'xcode', 'version': 1}
(catalog / 'Contents.json').write_text(json.dumps({'info': info}, indent=2) + '\n')
entries = []
chunks = []
for size, icon_types in ICNS_TYPES.items():
    for scale, icon_type in enumerate(icon_types, start=1):
        points = f'{size}x{size}'
        suffix = '@2x' if scale == 2 else ''
        name = f'icon_{points}{suffix}.png'
        filename = appicon / name
        icons[size * scale].save(filename)
        entries.append({'filename': name, 'idiom': 'mac', 'scale': f'{scale}x', 'size': points})
        png = filename.read_bytes()
        chunks.append(struct.pack('>4sI', icon_type, len(png) + 8) + png)
(appicon / 'Contents.json').write_text(json.dumps({'images': entries, 'info': info}, indent=2) + '\n')

content = b''.join(chunks)
with tempfile.NamedTemporaryFile(dir=mac_dir, suffix='.icns', delete=False) as staged:
    staged.write(struct.pack('>4sI', b'icns', len(content) + 8))
    staged.write(content)
staged_file = Path(staged.name)
staged_file.chmod(0o644)
staged_file.replace(mac_dir / 'Application.icns')
