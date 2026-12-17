#!/usr/bin/env python3
"""Verify three standalone title captures against the original H.264 source and both title plates.
Run python3 Scripts/test-title.py [directory of TitleEarly, TitleLater, TitleLoop PNGs].
"""

import argparse
import subprocess
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
CONTENT = ROOT / "Content"


def keyframes():
    raw = subprocess.check_output(
        [
            "ffmpeg",
            "-v",
            "error",
            "-i",
            str(CONTENT / "Movies/CapitalRacing.mp4"),
            "-an",
            "-vf",
            "scale=320:180:flags=area",
            "-f",
            "rawvideo",
            "-pix_fmt",
            "rgb24",
            "-",
        ]
    )
    return np.frombuffer(raw, dtype=np.uint8).reshape(-1, 180, 320, 3).astype("f")


def artwork(filename, w, h):
    return np.asarray(
        Image.open(CONTENT / "Art/Title" / filename)
        .convert("RGBA")
        .resize((w, h), Image.Resampling.LANCZOS),
        dtype="f",
    )


def color_check(crop, asset):
    white = (asset[..., 3] > 198) & (asset[..., 0] > 207) & (asset[..., 2] > 185)
    lime = (asset[..., 3] > 198) & (asset[..., 1] > 200) & (asset[..., 2] < 75)
    sampled = crop[lime]
    green = np.mean(
        (sampled[:, 1] > 141)
        & (sampled[:, 1] - sampled[:, 0] > 34)
        & (sampled[:, 1] - sampled[:, 2] > 80)
    )
    paper = np.mean(np.min(crop[white], axis=1) > 142)
    return paper, green


def decode(path):
    with Image.open(path) as photo:
        img = photo.convert("RGB")
        scale = min(img.width / 1280, img.height / 720)
        w, h = round(1280 * scale), round(720 * scale)
        x, y = (img.width - w) // 2, (img.height - h) // 2
        letter = np.array(img)
        letter[
            max(0, y - 2) : min(img.height, y + h + 2),
            max(0, x - 2) : min(img.width, x + w + 2),
        ] = 0
        frame = img.crop((x, y, x + w, y + h))
    pixels = np.asarray(frame.resize((1280, 720), Image.Resampling.BILINEAR), dtype="f")
    return (
        np.asarray(frame.resize((320, 180), Image.Resampling.BOX), dtype="f"),
        pixels,
        letter.max(),
    )


def rms(a):
    return float(np.sqrt(np.mean(a * a)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "shots", nargs="?", type=Path, default=ROOT / "Captures" / "Packaged"
    )
    args = parser.parse_args()
    source = keyframes()
    logos = artwork("Logo.png", 600, 200)
    prompts = artwork("Continue.png", 460, 72)
    # Only the face, hair and jacket move strongly. Exclude both the title
    # and pulsing button hint from all video-match and motion metrics.
    faces = source[:, 10:70, 66:135]
    mask = np.ones((180, 320), dtype=bool)
    mask[11:64, 138:290] = False
    mask[153:174, 150:268] = False
    observed = []
    ok = True
    for name in ["TitleEarly", "TitleLater", "TitleLoop"]:
        frame, photo, letter = decode(args.shots / (name + ".png"))
        face = frame[10:70, 66:135]
        observed.append(face)
        err = np.sqrt(np.mean((faces - face) ** 2, axis=(1, 2, 3)))
        idx = int(err.argmin())
        footage = float(np.mean(np.abs(source[idx, mask] - frame[mask])))
        color = color_check(photo[51:251, 556:1156], logos)
        prompt = color_check(photo[618:690, 606:1066], prompts)
        passed = (
            footage < 14
            and err[idx] < 22
            and min(*color, *prompt) > 0.67
            and letter <= 10
        )
        print(
            f"{name}: best H.264 frame {idx:3d}/{len(source)} ({idx / 24:.3f}s), clean RGB MAE {footage:.2f}, "
            f"face RMSE {err[idx]:.2f}, logo white/lime {color[0]:.0%}/{color[1]:.0%}, "
            f"prompt white/lime {prompt[0]:.0%}/{prompt[1]:.0%}, border {letter}, {'PASS' if passed else 'FAIL'}"
        )
        ok &= passed
    early, later, loop = observed
    motion = rms(later - early), rms(later - loop)
    moving = min(motion) > 4.5
    print(
        f"Video motion RMS early-later {motion[0]:.2f}, later-loop {motion[1]:.2f} "
        f"(excluding title) {'PASS' if moving else 'FAIL'}"
    )
    return int(not (ok and moving))


if __name__ == "__main__":
    raise SystemExit(main())
