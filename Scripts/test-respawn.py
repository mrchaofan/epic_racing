#!/usr/bin/env python3
"""Compare packaged respawn screenshots with the two supplied illustrations."""
import argparse
import math
from pathlib import Path

from PIL import Image, ImageChops, ImageStat


ROOT = Path(__file__).resolve().parents[1]
ART = ROOT / "Content" / "Art" / "Respawn"
# Half-open bounds measured directly from the 1672 x 941 source PNGs.
BARS = {"Wrecked": (666, 357, 1006, 365), "Busted": (168, 450, 474, 458)}


def reference(source, size, bounds):
    w, h = size
    scale = min(w / source.width, h / source.height)
    dx, dy = (w - scale * source.width) / 2, (h - scale * source.height) / 2
    expected = source.transform(
        size, Image.Transform.AFFINE,
        (1 / scale, 0, -dx / scale, 0, 1 / scale, -dy / scale),
        Image.Resampling.BILINEAR, fillcolor="black",
    )
    x0, y0, x1, y1 = bounds
    bar = (round(dx + x0 * scale), round(dy + y0 * scale),
           round(dx + x1 * scale), round(dy + y1 * scale))
    # Exclude one pixel of rounding at letterbox edges.
    px, py = max(0, int(dx) - 1), max(0, int(dy) - 1)
    frame = (px, py, w - px, h - py)
    return expected, bar, frame


def green(pixel):
    r, g, b = pixel
    return g >= 145 and g - r >= 45 and g - b >= 65


def progress(shot, bar):
    left, top, right, bottom = bar
    pixels = shot.load()
    # Check several centre rows. Avoid antialiasing near the stroke edges.
    rows = range(top + (bottom - top) // 4, bottom - (bottom - top) // 4)
    columns = [sum(green(pixels[x, y]) for y in rows) * 2 >= len(rows)
               for x in range(left, right)]
    filled = sum(columns)
    # A contiguous left-aligned fill must account for the measured area.
    holes = filled - sum(columns[:filled])
    # Detect thin remains of the fixed bar above/below the new one.
    tail = min(right, left + filled + 3)
    residual = sum(any(green(pixels[x, y]) for y in range(top - 2, bottom + 2))
                   for x in range(tail, right))
    return filled / len(columns), holes, residual


def compare(path, expected, bar, frame, seconds):
    with Image.open(path) as image:
        shot = image.convert("RGB")
    if shot.size != expected.size:
        raise ValueError(f"expected {expected.size}, got {shot.size}")
    diff = ImageChops.difference(shot, expected)
    stats = ImageStat.Stat(diff)
    mae = sum(stats.mean) / 3
    rmse = math.sqrt(sum(stats.sum2) / (3 * shot.width * shot.height))
    outside = Image.new("L", shot.size, 255)
    outside.paste(0, frame)
    black = max((hi for _, hi in ImageStat.Stat(shot, outside).extrema), default=0) if outside.getbbox() else 0
    art = Image.new("L", shot.size)
    art.paste(255, frame)
    x0, y0, x1, y1 = bar
    art.paste(0, (x0 - 5, y0 - 5, x1 + 5, y1 + 5))
    art_mae = sum(ImageStat.Stat(diff, art).mean) / 3
    ratio, holes, tail = progress(shot, bar)
    expected_ratio = seconds / 5
    passed = (art_mae <= 9 and rmse <= 20 and black <= 6 and
              abs(ratio - expected_ratio) <= 0.04 and holes <= 2 and tail <= 2)
    print(f"{path.name}: {shot.width}x{shot.height} RGB MAE {mae:.2f}/255 "
          f"RMSE {rmse:.2f}, art MAE {art_mae:.2f}, border max {black}, "
          f"green {ratio:.1%} (expected {expected_ratio:.0%} at {seconds}s), "
          f"holes {holes}px, residual {tail}px  {'PASS' if passed else 'FAIL'}")
    return passed


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", nargs="?", type=Path, default=ROOT / "Captures" / "Packaged", help="Directory containing the four PNG captures")
    parser.add_argument("--size", type=int, nargs=2, default=(1280, 720), metavar=("WIDTH", "HEIGHT"))
    args = parser.parse_args()
    if min(args.size) < 360:
        parser.error("both dimensions must be at least 360 pixels")
    passed = True
    for name, bounds in BARS.items():
        try:
            with Image.open(ART / f"{name}.png") as source:
                if source.size != (1672, 941):
                    raise ValueError(f"{name} source {source.size} has changed; remeasure the progress track")
                expected, bar, frame = reference(source.convert("RGB"), tuple(args.size), bounds)
        except (OSError, ValueError) as error:
            print(f"FAIL {name}: {error}")
            passed = False
            continue
        for suffix, seconds in (("Early", 0.5), ("", 2.5)):
            path = args.directory / f"{name}{suffix}.png"
            try:
                passed &= compare(path, expected, bar, frame, seconds)
            except (OSError, ValueError) as error:
                print(f"FAIL {path.name}: {error}")
                passed = False
    return int(not passed)


if __name__ == "__main__":
    raise SystemExit(main())
