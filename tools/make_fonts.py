#!/usr/bin/env python3
"""Generates src/fonts/*.cpp and src/lang_data.cpp from open-licence fonts and languages.py.

Needs: pip install pillow arabic-reshaper python-bidi
Font files are downloaded once, from a fixed version of Google Fonts, into .fonts-cache/.
"""
import concurrent.futures as cf
import re
import urllib.parse
import urllib.request
from pathlib import Path

import arabic_reshaper
from bidi.algorithm import get_display
from PIL import Image, ImageDraw, ImageFont, features

from languages import KEYS, LANGUAGES

ROOT = Path(__file__).resolve().parent.parent
CACHE = ROOT / ".fonts-cache"
COMMIT = "d50d12f162efc7bde4ce60f64b03949c56c9f317"
SIZES = {"XS": 18, "S": 22, "M": 28, "L": 40, "H": 128}
BASELINE = {"XS": 18, "S": 22, "M": 28, "L": 40, "H": 127}   # distance from the top of a line
THRESHOLD = 120

# file, then variable-font axes in file order for (XS/S, M/L/H), then scale
INTER = ("inter/Inter[opsz,wght].ttf", (14, 520), (20, 640), .95)
FREDOKA = ("fredoka/Fredoka[wdth,wght].ttf", (500, 100), (620, 100), 1.0)
PLEX = ("ibmplexserif/IBMPlexSerif-Medium.ttf", "ibmplexserif/IBMPlexSerif-SemiBold.ttf", None, .95)
CHAKRA = ("chakrapetch/ChakraPetch-Medium.ttf", "chakrapetch/ChakraPetch-SemiBold.ttf", None, 1.0)
CINZEL = ("cinzel/Cinzel[wght].ttf", (700,), (750,), .90)
PLAYFAIR = ("playfairdisplay/PlayfairDisplay[wght].ttf", (700,), (800,), .97)
COMFORTAA = ("comfortaa/Comfortaa[wght].ttf", (700,), (700,), .90)
NUNITO = ("nunito/Nunito[wght].ttf", (700,), (850,), .98)
EXO = ("exo2/Exo2[wght].ttf", (560,), (650,), 1.0)
FORUM = ("forum/Forum-Regular.ttf", "forum/Forum-Regular.ttf", None, 1.08)
LORA = ("lora/Lora[wght].ttf", (700,), (700,), .97)          # keeps its thin strokes at small sizes
LIMELIGHT = ("limelight/Limelight-Regular.ttf", "limelight/Limelight-Regular.ttf", None, .95)
# theme: main font, Cyrillic, large sizes (or None = main), small sizes (or None = main and Cyrillic)
THEMES = {"Modern": (INTER, INTER, None, None), "Fun": (FREDOKA, NUNITO, None, None), "Serious": (PLEX, PLEX, None, None),
          "Futuristic": (CHAKRA, EXO, None, None), "Ancient": (CINZEL, FORUM, None, None),
          "Vintage": (PLAYFAIR, PLAYFAIR, LIMELIGHT, LORA), "Orbit": (COMFORTAA, COMFORTAA, None, None)}
# companion sets for other scripts
COMPANIONS = {
    "SansJa": ("notosansjp/NotoSansJP[wght].ttf", (560,), (650,), .92),
    "SerifJa": ("notoserifjp/NotoSerifJP[wght].ttf", (700,), (750,), .92),
    "RoundJa": ("mplusrounded1c/MPLUSRounded1c-Bold.ttf", "mplusrounded1c/MPLUSRounded1c-Bold.ttf", None, .92),
    "SansZh": ("notosanssc/NotoSansSC[wght].ttf", (560,), (650,), .92),
    "SerifZh": ("notoserifsc/NotoSerifSC[wght].ttf", (700,), (750,), .92),
    "SansAr": ("vazirmatn/Vazirmatn[wght].ttf", (600,), (700,), .92),
    "SerifAr": ("notonaskharabic/NotoNaskhArabic[wght].ttf", (650,), (700,), .98),
}
LATIN = "".join(map(chr, range(32, 127))) + "".join(map(chr, range(0xA1, 0x100))) + "ŒœŸ’"
CYRILLIC = "".join(map(chr, range(0x410, 0x450))) + "ЁёЄєІіЇїҐґ"
LARGE_KEYS = "today tomorrow not_updated offline no_timers min hours hours_min low".split()


def fetch(path):
    target = CACHE / Path(path).name
    if not target.exists():
        CACHE.mkdir(exist_ok=True)
        url = f"https://raw.githubusercontent.com/google/fonts/{COMMIT}/ofl/{urllib.parse.quote(path)}"
        part = target.with_suffix(".part")
        part.write_bytes(urllib.request.urlopen(url, timeout=120).read())
        part.rename(target)
    return str(target)


def visual(text):
    """Arabic as it appears from left to right, letters joined, placeholders intact."""
    marks = re.findall(r"\{\w\}", text)
    for i, mark in enumerate(marks):
        text = text.replace(mark, str(i + 1), 1)
    reshaper = arabic_reshaper.ArabicReshaper({"delete_harakat": True, "support_ligatures": True})
    text = get_display(reshaper.reshape(text), base_dir="R")
    for i, mark in enumerate(marks):
        text = text.replace(str(i + 1), mark, 1)
    return text


def shaped(lang):
    if not lang["rtl"]:
        return lang
    f = lambda v: visual(v) if isinstance(v, str) else [visual(x) for x in v]
    return {k: f(v) if k not in ("code", "rtl", "short") else v for k, v in lang.items()}


def upper(s):
    return s.replace("ß", "SS").upper()


def strings(lang):
    for k in ("texts", "days", "months", "presets", "sky", "themes"):
        yield from lang[k]
    yield from (lang["name"], lang["date"], lang["row"])


def load(source, role):
    small, large, scale = source[1], source[2], source[3]
    first = role in ("XS", "S")
    size = round(SIZES[role] * scale)
    if isinstance(small, str):
        return ImageFont.truetype(fetch(source[0] if first else source[1]), size)
    font = ImageFont.truetype(fetch(source[0]), size)
    font.set_variation_by_axes(list(small if first else large))
    return font


def render(name, role, parts):
    """parts: list of (font source, characters)."""
    data, glyphs = [], []
    for source, chars in parts:
        font = load(source, role)
        ascent = font.getmetrics()[0]
        # Digits of one height, where the font has both kinds.
        lining = {"features": ["lnum"]} if features.check("raqm") else {}
        for ch in chars:
            x0, y0, x1, y1 = font.getbbox(ch, **lining)
            w, h = max(0, x1 - x0), max(0, y1 - y0)
            offset = len(data)
            if w and h:
                im = Image.new("L", (w, h))
                ImageDraw.Draw(im).text((-x0, -y0), ch, 255, font=font, **lining)
                px = im.load()
                for y in range(h):
                    for bx in range(0, w, 8):
                        data.append(sum(0x80 >> b for b in range(8) if bx + b < w and px[bx + b, y] >= THRESHOLD))
            glyphs.append((ord(ch), f"{{{ord(ch)},{offset},{w},{h},{x0},{y0 - ascent + BASELINE[role]},{round(font.getlength(ch, **lining))}}}"))
    glyphs.sort()
    n = f"{name}{role}"
    return (f"static const uint8_t b{n}[] = {{{','.join(map(str, data)) or '0'}}};\n"
            f"static const Glyph g{n}[] = {{{','.join(g for _, g in glyphs)}}};\n"
            f"extern const Font kFont{n} = {{b{n}, g{n}, {len(glyphs)}, {BASELINE[role]}}};\n"), len(data) + 12 * len(glyphs)


def build(job):
    name, roles = job
    out, size = ["// Generated by tools/make_fonts.py. Do not edit.\n#include \"../gfx.h\"\n"], 0
    for role, parts in roles:
        text, n = render(name, role, parts)
        out.append(text)
        size += n
    (ROOT / f"src/fonts/{name.lower()}.cpp").write_text("".join(out))
    return name, size


def c(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def write_languages(langs):
    rows = []
    for l in langs:
        arr = lambda v: "{" + ", ".join(map(c, v)) + "}"
        rows.append(f"    {{{c(l['code'])}, {c(l['name'])}, {'true' if l['rtl'] else 'false'},\n     {arr(l['texts'])},\n     "
                    f"{arr(l['days'])},\n     {arr(l['months'])},\n     {c(l['date'])}, {c(l['row'])}, {c(l['short'])},\n     "
                    f"{arr(l['presets'])},\n     {arr(l['sky'])},\n     {arr(l['themes'])}}},\n")
    (ROOT / "src/lang_data.cpp").write_text(
        "// Generated by tools/make_fonts.py from tools/languages.py. Do not edit.\n#include \"lang.h\"\n\n"
        "extern const Language kLanguages[kLanguageCount] = {\n" + "".join(rows) + "};\n")
    names = "".join(f"    {''.join(p.title() for p in k.split('_'))},\n" for k in KEYS)
    (ROOT / "src/lang_keys.h").write_text(
        f"// Generated by tools/make_fonts.py. Do not edit.\n#pragma once\n\nconstexpr int kLanguageCount = {len(langs)};\n"
        f"enum class Text {{\n{names}    Count\n}};\n")


def main():
    langs = [shaped(l) for l in LANGUAGES]
    write_languages(langs)
    everything = "".join("".join(strings(l)) for l in langs) + (ROOT / "include/config.h").read_text()
    large = "0123456789-°/ hm" + "".join(l["texts"][KEYS.index(k)] for l in langs for k in LARGE_KEYS)
    large += upper(large)
    cjk = lambda s: {ch for ch in s if 0x2E80 <= ord(ch) <= 0x9FFF or 0xFF00 <= ord(ch) <= 0xFF60}
    by_script = {
        "Ja": cjk("".join("".join(strings(l)) for l in langs if l["code"] == "ja") + (ROOT / "include/config.h").read_text()),
        "Zh": cjk("".join("".join(strings(l)) for l in langs if l["code"] == "zh-Hans")),
        "Ar": {ch for ch in everything if 0x600 <= ord(ch) <= 0x6FF or 0xFB50 <= ord(ch) <= 0xFEFF},
    }
    pick = lambda chars, role: sorted(set(chars) & set(large)) if role == "L" else sorted(set(chars))
    jobs = []
    for name, (main_font, cyr, title, small) in THEMES.items():
        roles = []
        for role in SIZES:
            font = title if title and role in ("L", "H") else main_font
            other = small if small and role in ("XS", "S") else cyr
            font = small if small and role in ("XS", "S") else font
            parts = [(font, "-0123456789°")] if role == "H" else [(font, pick(LATIN, role)), (other, pick(CYRILLIC, role))]
            roles.append((role, parts))
        jobs.append((name, roles))
    for name, source in COMPANIONS.items():
        jobs.append((name, [(r, [(source, pick(by_script[name[-2:]], r))]) for r in SIZES if r != "H"]))
    sources = {p for s in [*COMPANIONS.values(), *(f for t in THEMES.values() for f in t if f)] for p in s[:2] if isinstance(p, str)}
    with cf.ThreadPoolExecutor(8) as pool:
        list(pool.map(fetch, sources))
    (ROOT / "src/fonts").mkdir(exist_ok=True)
    with cf.ProcessPoolExecutor() as pool:
        sizes = dict(pool.map(build, jobs))
    print({k: f"{v // 1024}K" for k, v in sizes.items()}, "total", sum(sizes.values()) // 1024, "KB")


if __name__ == "__main__":
    main()
