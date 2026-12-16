"""Resize the original app icon for Windows and Unreal's Mac build paths."""

import json
import struct
import tempfile
from pathlib import Path

from PIL import Image


BUILD = Path(__file__).resolve().parents[1] / 'Build'
WINDOWS_SIZES = (16, 24, 32, 48, 64, 128, 256)
# PNG-backed ICNS type codes in 1×, 2× order for each point size.
ICNS_TYPES = {
    16: (b'icp4', b'ic11'),
    32: (b'icp5', b'ic12'),
    128: (b'ic07', b'ic13'),
    256: (b'ic08', b'ic14'),
    512: (b'ic09', b'ic10'),
}

with Image.open(BUILD / 'ApplicationIcon.png') as source:
    if source.width != source.height:
        raise ValueError('The icon source must be square')
    pixel_sizes = set(WINDOWS_SIZES) | {size * scale for size in ICNS_TYPES for scale in (1, 2)}
    icons = {size: source.resize((size, size), Image.Resampling.LANCZOS) for size in pixel_sizes}

windows_dir = BUILD / 'Windows'
windows_dir.mkdir(parents=True, exist_ok=True)
frames = [icons[size].convert('RGBA') for size in WINDOWS_SIZES]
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
