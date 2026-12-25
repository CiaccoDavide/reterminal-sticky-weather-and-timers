#!/usr/bin/env python3
"""Builds docs/images from the screens written by `pio test -e native`. Needs Pillow.

The device pictures are mockups: firmware output placed on a photo of a Sticky.
"""
from pathlib import Path
from PIL import Image, ImageChops, ImageFilter

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "docs/images"
K = 2                                                     # enlargement of the photo
QUAD = [(147, 57), (658, 56), (662, 923), (142, 923)]      # visible screen area in the photo


def solve(a, b):
    n = len(b)
    m = [row[:] + [v] for row, v in zip(a, b)]
    for i in range(n):
        p = max(range(i, n), key=lambda r: abs(m[r][i]))
        m[i], m[p] = m[p], m[i]
        for r in range(n):
            if r != i:
                f = m[r][i] / m[i][i]
                m[r] = [x - f * y for x, y in zip(m[r], m[i])]
    return [m[i][n] / m[i][i] for i in range(n)]


def warp(im, quad, size):
    """Perspective transform placing the corners of `im` on `quad`."""
    w, h = im.size
    a, b = [], []
    for (x, y), (u, v) in zip(quad, [(0, 0), (w, 0), (w, h), (0, h)]):
        a += [[x, y, 1, 0, 0, 0, -u * x, -u * y], [0, 0, 0, x, y, 1, -v * x, -v * y]]
        b += [u, v]
    return im.transform(size, Image.Transform.PERSPECTIVE, solve(a, b), Image.Resampling.BICUBIC)


def device(name):
    photo = Image.open(ROOT / "docs/source/sticky-photo.jpg").convert("RGB")
    size = (photo.width * K, photo.height * K)
    photo = photo.resize(size, Image.Resampling.LANCZOS)
    quad = [(x * K, y * K) for x, y in QUAD]
    screen = Image.open(ROOT / f"preview/{name}.pgm").convert("L").point(lambda v: 255 if v > 128 else 0)
    screen = screen.resize((960, 1600), Image.Resampling.LANCZOS)
    ink = warp(screen, quad, size).filter(ImageFilter.GaussianBlur(0.8))
    area = warp(Image.new("L", screen.size, 255), quad, size).filter(ImageFilter.GaussianBlur(1.5))
    # Paper follows the light in the photo, brighter at the top.
    column = Image.new("L", (1, size[1]))
    column.putdata([round(152 - 36 * y / size[1]) for y in range(size[1])])
    paper = column.resize(size)
    grain = Image.effect_noise(size, 5)
    paper = ImageChops.add(paper, grain, 1, -128)
    black = ImageChops.add(Image.new("L", size, 36), grain, 1, -128)
    photo.paste(Image.composite(paper, black, ink).convert("RGB"), (0, 0), area)
    return photo.crop((40, 0, 1610, 2180)).point(lambda v: min(255, round(v * 1.35)))


OUT.mkdir(parents=True, exist_ok=True)
left, right = device("readme_weather_dark"), device("readme_timers_dark")
hero = Image.new("RGB", (left.width * 2, left.height))
hero.paste(left, (0, 0))
hero.paste(right, (left.width, 0))
hero.resize((1600, round(1600 * hero.height / hero.width)), Image.Resampling.LANCZOS).save(
    OUT / "device-mockup.jpg", quality=88)
for source, target in [("readme_weather_dark", "weather-dark"), ("readme_timers_dark", "timers-dark"),
                       ("readme_weather_light", "weather-light"), ("readme_timers_light", "timers-light"),
                       ("meteo_vecchio", "weather-stale"), ("timer_suona", "timer-ringing"),
                       ("batteria", "low-battery")]:
    Image.open(ROOT / f"preview/{source}.pgm").save(OUT / f"{target}.png", optimize=True)
