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


def screen(name):
    return Image.open(ROOT / f"preview/{name}.pgm").convert("L")


def sheet(names, columns, scale=1.0, gap=16):
    w, h = round(480 * scale), round(800 * scale)
    rows = -(-len(names) // columns)
    out = Image.new("L", (columns * w + (columns - 1) * gap, rows * h + (rows - 1) * gap), 128)
    for i, name in enumerate(names):
        im = screen(name)
        out.paste(im if scale == 1 else im.resize((w, h), Image.Resampling.LANCZOS),
                  (i % columns * (w + gap), i // columns * (h + gap)))
    return out


OUT.mkdir(parents=True, exist_ok=True)
devices = [device(n) for n in ("futuristic_weather_dark", "vintage_timers_light", "orbit_weather_dark")]
hero = Image.new("RGB", (devices[0].width * 3, devices[0].height))
for i, im in enumerate(devices):
    hero.paste(im, (i * im.width, 0))
hero.resize((1800, round(1800 * hero.height / hero.width)), Image.Resampling.LANCZOS).save(
    OUT / "device-mockup.jpg", quality=88)

for theme in ("modern", "fun", "serious", "futuristic", "ancient", "vintage", "orbit"):
    sheet([f"{theme}_weather_light", f"{theme}_timers_dark"], 2).save(OUT / f"theme-{theme}.png", optimize=True)
sheet(["lang_it_modern_weather", "lang_es_vintage_timers", "lang_fr_orbit_weather", "lang_de_futuristic_timers",
       "lang_nl_vintage_weather", "lang_pt_modern_timers", "lang_pt-BR_futuristic_weather", "lang_ru_orbit_timers",
       "lang_uk_modern_weather", "lang_ja_futuristic_timers", "lang_zh-Hans_vintage_weather", "lang_ar_modern_timers"],
      4, .75).save(OUT / "languages.png", optimize=True)
for source, target in [("futuristic_settings_dark", "settings"), ("state_stale", "weather-stale"),
                       ("state_ringing", "timer-ringing"), ("state_low_battery", "low-battery")]:
    screen(source).save(OUT / f"{target}.png", optimize=True)
