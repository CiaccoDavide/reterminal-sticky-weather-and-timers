#include "gfx.h"
#include <algorithm>
#include <cmath>
#include <cstring>

void Gfx::clear() { memset(frame_, invert_ ? 0x00 : 0xFF, kFrameBytes); }

static inline bool locate(int x, int y, bool flip, int &byte, uint8_t &mask)
{
    if (x < 0 || y < 0 || x >= kScreenW || y >= kScreenH) return false;
    if (flip) { x = kScreenW - 1 - x; y = kScreenH - 1 - y; }
    const int px = kScreenH - 1 - y;      // panel column
    byte = x * kPanelStride + px / 8;     // panel row = portrait x
    mask = static_cast<uint8_t>(0x80 >> (px & 7));
    return true;
}

void Gfx::pixel(int x, int y, Ink ink)
{
    int byte; uint8_t mask;
    if (!locate(x, y, flip_, byte, mask)) return;
    if ((ink == Black) != invert_) frame_[byte] &= ~mask; else frame_[byte] |= mask;
}

bool Gfx::is_black(int x, int y) const
{
    int byte; uint8_t mask;
    return locate(x, y, flip_, byte, mask) && !(frame_[byte] & mask);
}

void Gfx::rect(int x, int y, int w, int h, Ink ink)
{
    for (int i = x; i < x + w; ++i)
        for (int j = y; j < y + h; ++j) pixel(i, j, ink);
}

void Gfx::round_rect(int x, int y, int w, int h, int r, Ink ink)
{
    for (int j = 0; j < h; ++j) {
        const int dy = j < r ? r - j : j >= h - r ? j - (h - r - 1) : 0;
        const int inset = dy ? r - static_cast<int>(std::sqrt(static_cast<float>(r * r - (dy - 0.5f) * (dy - 0.5f)))) : 0;
        rect(x + inset, y + j, w - 2 * inset, 1, ink);
    }
}

void Gfx::frame_rect(int x, int y, int w, int h, int t, int r)
{
    round_rect(x, y, w, h, r, Black);
    round_rect(x + t, y + t, w - 2 * t, h - 2 * t, std::max(0, r - t), White);
}

void Gfx::disc(float cx, float cy, float r, Ink ink) { line(cx, cy, cx, cy, 2 * r, ink); }

void Gfx::line(float x0, float y0, float x1, float y1, float t, Ink ink)
{
    const float r = t / 2, dx = x1 - x0, dy = y1 - y0, len2 = dx * dx + dy * dy;
    for (int y = static_cast<int>(std::min(y0, y1) - r); y <= std::max(y0, y1) + r + 1; ++y) {
        for (int x = static_cast<int>(std::min(x0, x1) - r); x <= std::max(x0, x1) + r + 1; ++x) {
            const float k = len2 > 0 ? std::clamp(((x - x0) * dx + (y - y0) * dy) / len2, 0.0f, 1.0f) : 0;
            const float ex = x - x0 - k * dx, ey = y - y0 - k * dy;
            if (ex * ex + ey * ey <= r * r) pixel(x, y, ink);
        }
    }
}

TextAudit g_text_audit;

uint32_t utf8_next(const char *&s)
{
    const uint8_t c = static_cast<uint8_t>(*s++);
    if (c < 0x80) return c;
    int extra = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1;
    uint32_t code = c & (0x3F >> extra);
    while (extra-- && (static_cast<uint8_t>(*s) & 0xC0) == 0x80) code = code << 6 | (*s++ & 0x3F);
    return code;
}

int utf8_put(char *out, uint32_t c)
{
    if (c < 0x80) { out[0] = static_cast<char>(c); return 1; }
    if (c < 0x800) { out[0] = static_cast<char>(0xC0 | c >> 6); out[1] = static_cast<char>(0x80 | (c & 63)); return 2; }
    out[0] = static_cast<char>(0xE0 | c >> 12);
    out[1] = static_cast<char>(0x80 | (c >> 6 & 63));
    out[2] = static_cast<char>(0x80 | (c & 63));
    return 3;
}

static const Glyph *find_glyph(const Face &face, uint32_t code, const Font *&font)
{
    for (const Font *f : face.chain) {
        if (!f) continue;
        const Glyph *end = f->glyphs + f->count;
        const Glyph *g = std::lower_bound(f->glyphs, end, code, [](const Glyph &a, uint32_t c) { return a.code < c; });
        if (g != end && g->code == code) { font = f; return g; }
    }
    return nullptr;
}

int Gfx::text_width(const char *s, const Face &face)
{
    int w = 0;
    const Font *f;
    while (*s) if (const Glyph *g = find_glyph(face, utf8_next(s), f)) w += g->advance;
    return w;
}

int Gfx::text(int x, int y, const char *s, const Face &face, Align align, Ink ink)
{
    const int width = text_width(s, face);
    if (align == Align::Center) x -= width / 2;
    if (align == Align::Right) x -= width;
    while (*s) {
        const Font *f;
        const Glyph *g = find_glyph(face, utf8_next(s), f);
        if (!g) { ++g_text_audit.missing; continue; }
        const int stride = (g->w + 7) / 8;
        for (int j = 0; j < g->h; ++j)
            for (int i = 0; i < g->w; ++i)
                if (f->bits[g->offset + j * stride + i / 8] & (0x80 >> (i & 7))) pixel(x + g->x + i, y + g->y + j, ink);
        x += g->advance;
    }
    return width;
}
