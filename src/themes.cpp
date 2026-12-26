#include "themes.h"
#include <algorithm>
#include <cmath>

#define FONTS(n) extern const Font kFont##n##XS, kFont##n##S, kFont##n##M, kFont##n##L, kFont##n##H;
FONTS(Modern) FONTS(Fun) FONTS(Serious) FONTS(Futuristic) FONTS(Ancient) FONTS(Vintage) FONTS(Orbit)
#define SET(n) {&kFont##n##XS, &kFont##n##S, &kFont##n##M, &kFont##n##L, &kFont##n##H}

namespace {

constexpr int kLeft = 20, kWidth = kScreenW - 40;
constexpr float kPi = 3.14159265f;

struct Point { float x, y; };
float stroke(float s, float part) { return std::max(2.0f, s * part); }
Point polar(float cx, float cy, float r, float a) { return {cx + r * std::cos(a), cy + r * std::sin(a)}; }

void fill_poly(Gfx &g, const Point *p, int n, Ink ink)       // even-odd rule
{
    float top = p[0].y, bottom = p[0].y;
    for (int i = 1; i < n; ++i) { top = std::min(top, p[i].y); bottom = std::max(bottom, p[i].y); }
    for (int y = static_cast<int>(top); y <= bottom; ++y) {
        float cross[16];
        int count = 0;
        for (int i = 0; i < n && count < 16; ++i) {
            const Point &a = p[i], &b = p[(i + 1) % n];
            if ((a.y <= y) != (b.y <= y)) cross[count++] = a.x + (y - a.y) * (b.x - a.x) / (b.y - a.y);
        }
        std::sort(cross, cross + count);
        for (int i = 0; i + 1 < count; i += 2)
            for (int x = static_cast<int>(cross[i]); x <= cross[i + 1]; ++x) g.pixel(x, y, ink);
    }
}

void outline(Gfx &g, const Point *p, int n, float t)
{
    fill_poly(g, p, n, White);
    for (int i = 0; i < n; ++i) g.line(p[i].x, p[i].y, p[(i + 1) % n].x, p[(i + 1) % n].y, t, Black);
}

void arc(Gfx &g, float cx, float cy, float r, float from, float to, float t, Ink ink = Black)
{
    const int n = std::max(4, static_cast<int>(std::fabs(to - from) * r / 3));
    Point a = polar(cx, cy, r, from);
    for (int i = 1; i <= n; ++i) {
        const Point b = polar(cx, cy, r, from + (to - from) * i / n);
        g.line(a.x, a.y, b.x, b.y, t, ink);
        a = b;
    }
}

void ring(Gfx &g, float cx, float cy, float r, float t) { g.disc(cx, cy, r, Black); g.disc(cx, cy, r - t, White); }

// Smooth cloud from three discs and a base, grown by `d`.
void cloud_shape(Gfx &g, float x, float y, float s, float d, Ink ink)
{
    g.disc(x + s * .24f, y + s * .56f, s * .19f + d, ink);
    g.disc(x + s * .47f, y + s * .40f, s * .26f + d, ink);
    g.disc(x + s * .74f, y + s * .54f, s * .21f + d, ink);
    g.line(x + s * .24f, y + s * .60f, x + s * .74f, y + s * .60f, s * .30f + 2 * d, ink);
}

void face(Gfx &g, float cx, float cy, float s)
{
    const float eye = std::max(1.2f, s * .13f);
    g.disc(cx - s * .38f, cy - s * .15f, eye, Black);
    g.disc(cx + s * .38f, cy - s * .15f, eye, Black);
    arc(g, cx, cy, s * .42f, .15f * kPi, .85f * kPi, stroke(s, .13f));
}

void straight_hair(Gfx &g, int x, int y, int n, bool vertical) { g.rect(x, y, vertical ? 2 : n, vertical ? n : 1, Black); }

// --- Modern: light rounded lines ---------------------------------------------
void modern_frame(Gfx &g, const Box &b, bool on)
{
    if (on) g.round_rect(b.x, b.y, b.w, b.h, 12, Black); else g.frame_rect(b.x, b.y, b.w, b.h, 2, 12);
}
void modern_tab(Gfx &g, const Box &b) { g.round_rect(b.x + 6, b.y + 6, b.w - 12, b.h - 12, 12, Black); }
void modern_rule(Gfx &g, int y) { g.round_rect(kLeft, y - 1, kWidth, 3, 1, Black); }
void modern_gauge(Gfx &g, int x, int y, int w, int percent, bool rtl)
{
    g.frame_rect(x, y + 2, w, 10, 2, 5);
    const int fill = percent <= 0 ? 0 : std::max(8, w * percent / 100);
    if (fill) g.round_rect(rtl ? x + w - fill : x, y + 2, fill, 10, 5, Black);
}
void modern_sun(Gfx &g, float cx, float cy, float s)
{
    for (int i = 0; i < 8; ++i) {
        const Point a = polar(cx, cy, s * .33f, i * kPi / 4), b = polar(cx, cy, s * .43f, i * kPi / 4);
        g.line(a.x, a.y, b.x, b.y, stroke(s, .06f), Black);
    }
    ring(g, cx, cy, s * .23f, stroke(s, .055f));
}
void modern_cloud(Gfx &g, float x, float y, float s)
{
    cloud_shape(g, x, y, s, 0, Black);
    cloud_shape(g, x, y, s, -stroke(s, .055f), White);
}

// --- Fun: chunky blobs with faces --------------------------------------------
void fun_frame(Gfx &g, const Box &b, bool on)
{
    g.round_rect(b.x + 3, b.y + 4, b.w - 3, b.h - 4, 20, Black);       // shadow
    if (on) return g.round_rect(b.x, b.y, b.w, b.h, 20, Black);
    g.frame_rect(b.x, b.y, b.w - 3, b.h - 4, 3, 20);
}
void fun_tab(Gfx &g, const Box &b) { g.round_rect(b.x + 6, b.y + 6, b.w - 12, b.h - 12, 21, Black); }
void fun_rule(Gfx &g, int y)
{
    for (int x = kLeft + 2; x < kLeft + kWidth - 2; ++x) g.disc(x, y + 4 * std::sin((x - kLeft) * kPi / 14), 1.8f, Black);
}
void fun_hair(Gfx &g, int x, int y, int n, bool vertical)
{
    for (int i = 3; i < n - 2; i += 10) g.disc(vertical ? x + 1 : x + i, vertical ? y + i : y, vertical ? 2.2f : 1.5f, Black);
}
void fun_gauge(Gfx &g, int x, int y, int w, int percent, bool rtl)
{
    const int n = w / 14, lit = percent <= 0 ? 0 : std::max(1, (percent * n + 50) / 100);
    for (int i = 0; i < n; ++i) {
        const float cx = x + w * (i + .5f) / n;
        if ((rtl ? n - 1 - i : i) < lit) g.disc(cx, y + 7, 6, Black); else g.disc(cx, y + 7, 2, Black);
    }
}
void fun_sun(Gfx &g, float cx, float cy, float s)
{
    for (int i = 0; i < 10; ++i) {
        const float a = i * kPi / 5;
        const Point p[3] = {polar(cx, cy, s * .30f, a - .24f), polar(cx, cy, s * .48f, a), polar(cx, cy, s * .30f, a + .24f)};
        fill_poly(g, p, 3, Black);
    }
    ring(g, cx, cy, s * .28f, stroke(s, .06f));
    face(g, cx, cy + s * .02f, s * .26f);
}
void fun_cloud(Gfx &g, float x, float y, float s)
{
    cloud_shape(g, x, y, s, 0, Black);
    cloud_shape(g, x, y, s, -stroke(s, .075f), White);
    face(g, x + s * .49f, y + s * .52f, s * .25f);
}

// --- Serious: newspaper lines, solid icons ------------------------------------
void serious_frame(Gfx &g, const Box &b, bool on)
{
    g.rect(b.x, b.y, b.w, b.h, Black);
    if (!on) g.rect(b.x + 1, b.y + 1, b.w - 2, b.h - 2, White);
}
void serious_tab(Gfx &g, const Box &b) { g.rect(b.x, b.y, b.w, b.h, Black); }
void serious_rule(Gfx &g, int y) { g.rect(kLeft, y - 3, kWidth, 4, Black); g.rect(kLeft, y + 3, kWidth, 1, Black); }
void serious_gauge(Gfx &g, int x, int y, int w, int percent, bool rtl)
{
    const int fill = w * std::clamp(percent, 0, 100) / 100;
    g.rect(x, y + 11, w, 1, Black);
    g.rect(rtl ? x + w - fill : x, y + 5, fill, 7, Black);
    for (int i = 0; i <= 2; ++i) g.rect(x + (w - 1) * i / 2, y + 11, 1, 4, Black);
}
void serious_sun(Gfx &g, float cx, float cy, float s)
{
    for (int i = 0; i < 12; ++i) {
        const Point a = polar(cx, cy, s * .31f, i * kPi / 6), b = polar(cx, cy, s * .44f, i * kPi / 6);
        g.line(a.x, a.y, b.x, b.y, stroke(s, .03f), Black);
    }
    g.disc(cx, cy, s * .24f, Black);
}
void serious_cloud(Gfx &g, float x, float y, float s)
{
    cloud_shape(g, x, y, s, stroke(s, .04f), White);
    cloud_shape(g, x, y, s, 0, Black);
}

// --- Futuristic: cut corners and scales ---------------------------------------
void cut_panel(Gfx &g, int x, int y, int w, int h, int cut, Ink ink)
{
    for (int j = 0; j < h; ++j) {
        const int left = std::max(0, cut - j), right = std::max(0, cut - (h - 1 - j));
        g.rect(x + left, y + j, w - left - right, 1, ink);
    }
}
void future_frame(Gfx &g, const Box &b, bool on)
{
    const int cut = b.h < 40 ? 8 : 14;
    cut_panel(g, b.x, b.y, b.w, b.h, cut, Black);
    if (!on) cut_panel(g, b.x + 2, b.y + 2, b.w - 4, b.h - 4, cut - 1, White);
}
void future_tab(Gfx &g, const Box &b) { cut_panel(g, b.x + 6, b.y + 6, b.w - 12, b.h - 12, 14, Black); }
void future_rule(Gfx &g, int y)
{
    g.rect(kLeft, y - 2, 44, 6, Black);
    g.rect(kLeft + 44, y, kWidth - 44, 2, Black);
    for (int i = 0; i < 4; ++i) g.rect(kLeft + kWidth - 3 - i * 8, y - 4, 3, 5, Black);
}
void future_gauge(Gfx &g, int x, int y, int w, int percent, bool rtl)
{
    const int n = (w + 3) / 9, lit = percent <= 0 ? 0 : std::max(1, (percent * n + 50) / 100);
    for (int i = 0; i < n; ++i) {
        if ((rtl ? n - 1 - i : i) < lit) g.rect(x + i * 9, y, 6, 14, Black); else g.rect(x + i * 9, y + 12, 6, 2, Black);
    }
}
void future_sun(Gfx &g, float cx, float cy, float s)
{
    Point rim[8], core[8];
    for (int i = 0; i < 8; ++i) {
        rim[i] = polar(cx, cy, s * .24f, kPi / 8 + i * kPi / 4);
        core[i] = polar(cx, cy, s * .12f, kPi / 8 + i * kPi / 4);
        const Point a = polar(cx, cy, s * .33f, i * kPi / 4), b = polar(cx, cy, s * (i % 2 ? .40f : .47f), i * kPi / 4);
        g.line(a.x, a.y, b.x, b.y, stroke(s, .05f), Black);
    }
    outline(g, rim, 8, stroke(s, .05f));
    fill_poly(g, core, 8, Black);
}
void future_cloud(Gfx &g, float x, float y, float s)
{
    static constexpr Point shape[] = {{.14f, .74f}, {.05f, .64f}, {.05f, .52f}, {.15f, .42f}, {.25f, .42f}, {.25f, .30f},
                                      {.38f, .17f}, {.56f, .17f}, {.69f, .30f}, {.69f, .38f}, {.83f, .38f}, {.94f, .49f},
                                      {.94f, .63f}, {.83f, .74f}};
    constexpr int n = sizeof(shape) / sizeof(shape[0]);
    Point p[n];
    for (int i = 0; i < n; ++i) p[i] = {x + shape[i].x * s, y + shape[i].y * s};
    outline(g, p, n, stroke(s, .05f));
}

// --- Ancient: carved tablets, Greek key ---------------------------------------
// Plate with quarter circles taken out of the corners.
void notched(Gfx &g, int x, int y, int w, int h, int r, Ink ink)
{
    for (int j = 0; j < h; ++j) {
        const int d = std::min(j, h - 1 - j);
        const int inset = d < r ? static_cast<int>(std::sqrt(static_cast<float>(r * r - d * d))) : 0;
        g.rect(x + inset, y + j, w - 2 * inset, 1, ink);
    }
}
void ancient_frame(Gfx &g, const Box &b, bool on)
{
    notched(g, b.x, b.y, b.w, b.h, 9, Black);
    if (on) return;
    notched(g, b.x + 2, b.y + 2, b.w - 4, b.h - 4, 9, White);
}
void ancient_tab(Gfx &g, const Box &b) { notched(g, b.x + 5, b.y + 5, b.w - 10, b.h - 10, 10, Black); }
void ancient_rule(Gfx &g, int y)
{
    // One key: 20 wide, 12 high, in a 2-pixel line.
    static constexpr uint8_t key[][4] = {{0, 10, 20, 2}, {0, 0, 2, 12}, {0, 0, 16, 2}, {14, 0, 2, 8}, {6, 6, 10, 2}, {6, 4, 2, 4}};
    for (int i = 0; i < kWidth / 20; ++i)
        for (const auto &k : key) g.rect(kLeft + i * 20 + k[0], y - 5 + k[1], k[2], k[3], Black);
}
void ancient_gauge(Gfx &g, int x, int y, int w, int percent, bool rtl)
{
    // Tally: strokes for the counted part, dots for the rest.
    const int n = (w + 5) / 9, lit = percent <= 0 ? 0 : std::max(1, (percent * n + 50) / 100);
    for (int i = 0; i < n; ++i) {
        const int cx = x + i * 9 + 1;
        if ((rtl ? n - 1 - i : i) < lit) {
            g.rect(cx, y, 3, 14, Black); g.rect(cx - 1, y, 5, 2, Black); g.rect(cx - 1, y + 12, 5, 2, Black);
        } else g.rect(cx, y + 6, 3, 3, Black);
    }
}
void ancient_sun(Gfx &g, float cx, float cy, float s)
{
    for (int i = 0; i < 16; ++i) {
        const float a = i * kPi / 8, half = i % 2 ? .06f : .15f;
        const Point p[3] = {polar(cx, cy, s * .29f, a - half), polar(cx, cy, s * (i % 2 ? .42f : .49f), a), polar(cx, cy, s * .29f, a + half)};
        fill_poly(g, p, 3, Black);
    }
    ring(g, cx, cy, s * .26f, stroke(s, .035f));
    if (s < 60) { g.disc(cx, cy, s * .09f, Black); return; }
    // Classical mask: brows, eyes, nose, mouth.
    const float t = stroke(s, .022f);
    arc(g, cx - s * .10f, cy - s * .02f, s * .065f, 1.15f * kPi, 1.85f * kPi, t);
    arc(g, cx + s * .10f, cy - s * .02f, s * .065f, 1.15f * kPi, 1.85f * kPi, t);
    g.disc(cx - s * .10f, cy - s * .03f, s * .022f, Black);
    g.disc(cx + s * .10f, cy - s * .03f, s * .022f, Black);
    g.line(cx, cy - s * .06f, cx - s * .02f, cy + s * .06f, t, Black);
    g.line(cx - s * .02f, cy + s * .06f, cx + s * .02f, cy + s * .06f, t, Black);
    arc(g, cx, cy + s * .08f, s * .07f, .2f * kPi, .8f * kPi, t);
}
void spiral(Gfx &g, float cx, float cy, float r, float start, float turn, float t)
{
    Point a = polar(cx, cy, r, start);
    for (int i = 1; i <= 24; ++i) {
        const Point b = polar(cx, cy, r * (1 - i / 27.0f), start + turn * i / 24);
        g.line(a.x, a.y, b.x, b.y, t, Black);
        a = b;
    }
}
void ancient_cloud(Gfx &g, float x, float y, float s)
{
    const float t = stroke(s, .04f);
    cloud_shape(g, x, y, s, 0, Black);
    cloud_shape(g, x, y, s, -t, White);
    spiral(g, x + s * .47f, y + s * .42f, s * .17f, kPi, 3.2f * kPi, t * .8f);
    if (s < 60) return;
    spiral(g, x + s * .24f, y + s * .58f, s * .11f, kPi, 2.6f * kPi, t * .8f);
    spiral(g, x + s * .75f, y + s * .57f, s * .12f, 0, -2.6f * kPi, t * .8f);
}

// --- Vintage: almanac frames and engraving ------------------------------------
void diamond(Gfx &g, float cx, float cy, float r, Ink ink)
{
    const Point p[4] = {{cx - r, cy}, {cx, cy - r}, {cx + r, cy}, {cx, cy + r}};
    fill_poly(g, p, 4, ink);
}
void vintage_frame(Gfx &g, const Box &b, bool on)
{
    g.rect(b.x, b.y, b.w, b.h, Black);
    if (!on) g.rect(b.x + 2, b.y + 2, b.w - 4, b.h - 4, White);
    const Ink line = on ? White : Black, back = on ? Black : White;
    g.rect(b.x + 4, b.y + 4, b.w - 8, b.h - 8, line);
    g.rect(b.x + 5, b.y + 5, b.w - 10, b.h - 10, back);
    for (int i = 0; i < 4; ++i) {
        const float cx = i & 1 ? b.x + b.w - 5 : b.x + 4, cy = i & 2 ? b.y + b.h - 5 : b.y + 4;
        g.disc(cx, cy, 5, back);
        diamond(g, cx, cy, 3, line);
    }
}
void vintage_tab(Gfx &g, const Box &b) { vintage_frame(g, {b.x + 5, b.y + 5, b.w - 10, b.h - 10}, true); }
void vintage_rule(Gfx &g, int y)
{
    const int mid = kScreenW / 2;
    for (int side = 0; side < 2; ++side) {
        const int x = side ? mid + 34 : kLeft;
        g.rect(x, y - 1, kWidth / 2 - 34, 1, Black);
        g.rect(x, y + 1, kWidth / 2 - 34, 2, Black);
        diamond(g, side ? mid + 20 : mid - 20, y, 4, Black);
        g.disc(side ? mid + 29 : mid - 29, y, 1.6f, Black);
    }
    diamond(g, mid, y, 7, Black);
    diamond(g, mid, y, 3, White);
}
void vintage_gauge(Gfx &g, int x, int y, int w, int percent, bool rtl)
{
    g.rect(x, y + 1, w, 12, Black);
    g.rect(x + 1, y + 2, w - 2, 10, White);
    const int fill = percent <= 0 ? 0 : std::max(4, (w - 2) * percent / 100), from = rtl ? x + w - 1 - fill : x + 1;
    for (int i = from; i < from + fill; ++i)
        for (int j = y + 2; j < y + 12; ++j) if ((i + j) % 4 < 2) g.pixel(i, j, Black);
    if (fill) g.rect(rtl ? from : from + fill - 1, y + 1, 2, 12, Black);
}
void vintage_sun(Gfx &g, float cx, float cy, float s)
{
    for (int i = 0; i < 24; ++i) {
        const float a = i * kPi / 12;
        if (s < 60 && i % 2) continue;
        const Point p = polar(cx, cy, s * .29f, a), q = polar(cx, cy, s * (i % 3 ? .38f : .48f), a);
        g.line(p.x, p.y, q.x, q.y, stroke(s, .018f), Black);
    }
    const float r = s * .24f;
    ring(g, cx, cy, r, stroke(s, .025f));
    for (int y = static_cast<int>(cy - r); y < cy + r; ++y) {          // engraved shade
        if (y % 4 > 1) continue;
        for (int x = static_cast<int>(cx); x < cx + r; ++x)
            if ((x - cx) * (x - cx) + (y - cy) * (y - cy) < r * r && x > cx + (cy - y) * .5f) g.pixel(x, y, Black);
    }
}
void vintage_cloud(Gfx &g, float x, float y, float s)
{
    const float t = stroke(s, .03f);
    cloud_shape(g, x, y, s, 0, Black);
    cloud_shape(g, x, y, s, -t, White);
    // Engraving lines, longer towards the base.
    for (int i = 0; i < 6; ++i) {
        const float ly = y + s * (.70f - i * .065f), inset = s * .035f * i;
        g.line(x + s * .30f + 3 * inset, ly, x + s * .86f - inset * .6f, ly, s < 60 ? 1 : 2, Black);
        if (s < 60) ++i;
    }
}

// --- Orbit: circles, rings and dots -------------------------------------------
void orbit_frame(Gfx &g, const Box &b, bool on)
{
    const int r = b.h / 2;
    if (on) return g.round_rect(b.x, b.y, b.w, b.h, r, Black);
    g.frame_rect(b.x, b.y, b.w, b.h, 2, r);
    g.disc(b.x + b.w - r * .30f, b.y + b.h - r * .30f, 7, White);              // a moon on the edge
    g.disc(b.x + b.w - r * .30f, b.y + b.h - r * .30f, 4, Black);
}
void orbit_tab(Gfx &g, const Box &b) { g.round_rect(b.x + 6, b.y + 6, b.w - 12, b.h - 12, (b.h - 12) / 2, Black); }
void orbit_rule(Gfx &g, int y)
{
    for (int x = kLeft + 3; x < kLeft + kWidth; x += 8) g.disc(x, y, 1.3f, Black);
    g.disc(kLeft + 60, y, 10, White); ring(g, kLeft + 60, y, 6, 2); g.disc(kLeft + 60, y, 2, Black);
    g.disc(kLeft + kWidth - 90, y, 7, White); g.disc(kLeft + kWidth - 90, y, 4, Black);
}
void orbit_hair(Gfx &g, int x, int y, int n, bool vertical)
{
    for (int i = 2; i < n; i += 6) g.disc(vertical ? x + 1 : x + i, vertical ? y + i : y, vertical ? 1.4f : 1.0f, Black);
}
void orbit_gauge(Gfx &g, int x, int y, int w, int percent, bool rtl)
{
    // A planet on its track.
    const float p = std::clamp(percent, 0, 100) / 100.0f, cx = rtl ? x + w - 6 - (w - 12) * p : x + 6 + (w - 12) * p;
    for (int i = 1; i < w; i += 5) g.disc(x + i, y + 7, .9f, Black);
    if (rtl) g.line(cx, y + 7, x + w - 1, y + 7, 3, Black); else g.line(x + 1, y + 7, cx, y + 7, 3, Black);
    g.disc(cx, y + 7, 6, Black);
    g.disc(cx, y + 7, 2.4f, White);
}
void orbit_sun(Gfx &g, float cx, float cy, float s)
{
    const float track = s * .42f;
    for (int i = 0; i < (s < 60 ? 14 : 30); ++i) {
        const Point p = polar(cx, cy, track, i * 2 * kPi / (s < 60 ? 14 : 30));
        g.disc(p.x, p.y, std::max(.9f, s * .012f), Black);
    }
    ring(g, cx, cy, s * .29f, stroke(s, .035f));
    g.disc(cx, cy, s * .18f, Black);
    for (const float a : {-.9f, 2.0f}) {
        const Point p = polar(cx, cy, track, a);
        g.disc(p.x, p.y, s * .085f, White);
        g.disc(p.x, p.y, s * .055f, Black);
    }
}
void orbit_cloud(Gfx &g, float x, float y, float s)
{
    const float t = stroke(s, .04f);
    cloud_shape(g, x, y, s, t * .4f, Black);
    cloud_shape(g, x, y, s, -t * .6f, White);
    // A ringed planet inside.
    if (s >= 60) ring(g, x + s * .47f, y + s * .43f, s * .15f, t * .7f);
    g.disc(x + s * .47f, y + s * .43f, s * (s < 60 ? .10f : .07f), Black);
}

}  // namespace

const Theme kThemes[kThemeCount] = {
    {SET(Modern), Companion::Sans, false, false, modern_frame, modern_tab, modern_rule, straight_hair, modern_gauge, modern_sun, modern_cloud},
    {SET(Fun), Companion::Round, false, false, fun_frame, fun_tab, fun_rule, fun_hair, fun_gauge, fun_sun, fun_cloud},
    {SET(Serious), Companion::Serif, false, false, serious_frame, serious_tab, serious_rule, straight_hair, serious_gauge, serious_sun, serious_cloud},
    {SET(Futuristic), Companion::Sans, true, false, future_frame, future_tab, future_rule, straight_hair, future_gauge, future_sun, future_cloud},
    {SET(Ancient), Companion::Serif, false, false, ancient_frame, ancient_tab, ancient_rule, straight_hair, ancient_gauge, ancient_sun, ancient_cloud},
    {SET(Vintage), Companion::Serif, false, false, vintage_frame, vintage_tab, vintage_rule, straight_hair, vintage_gauge, vintage_sun, vintage_cloud},
    {SET(Orbit), Companion::Round, false, true, orbit_frame, orbit_tab, orbit_rule, orbit_hair, orbit_gauge, orbit_sun, orbit_cloud},
};

void theme_icon(Gfx &g, const Theme &th, Sky sky, float x, float y, float s)
{
    const float t = s * .06f;
    switch (sky) {
    case Sky::Clear: case Sky::MostlyClear: th.sun(g, x + s / 2, y + s / 2, s); return;
    case Sky::Partly: th.sun(g, x + s * .66f, y + s * .36f, s * .72f); th.cloud(g, x, y + s * .20f, s * .85f); return;
    case Sky::Overcast: th.cloud(g, x, y + s * .08f, s); return;
    case Sky::Fog:
        th.cloud(g, x + s * .06f, y - s * .06f, s * .88f);
        g.line(x + s * .12f, y + s * .78f, x + s * .88f, y + s * .78f, t, Black);
        g.line(x + s * .24f, y + s * .92f, x + s * .76f, y + s * .92f, t, Black);
        return;
    default: break;
    }
    th.cloud(g, x + s * .06f, y - s * .08f, s * .88f);
    if (sky == Sky::Storm) {
        g.line(x + s * .55f, y + s * .64f, x + s * .42f, y + s * .80f, t, Black);
        g.line(x + s * .42f, y + s * .80f, x + s * .58f, y + s * .80f, t, Black);
        g.line(x + s * .58f, y + s * .80f, x + s * .46f, y + s * .96f, t, Black);
        return;
    }
    const int n = sky == Sky::HeavyRain ? 4 : 3;
    for (int i = 0; i < n; ++i) {
        const float cx = x + s * (n == 4 ? .20f + .20f * i : .28f + .22f * i);
        const bool dot = sky == Sky::Snow || sky == Sky::Hail || (sky == Sky::Freezing && i == 1);
        if (dot) g.disc(cx, y + s * (i == 1 ? .92f : .78f), s * (sky == Sky::Hail ? .065f : .05f), Black);
        else if (sky == Sky::Drizzle) g.line(cx, y + s * .76f, cx - s * .02f, y + s * .82f, t, Black);
        else g.line(cx + s * .04f, y + s * .74f, cx - s * .05f, y + s * .94f, t, Black);
    }
}

void theme_dial(Gfx &g, float cx, float cy, float r, int percent)
{
    for (int i = 0; i < 24; ++i) { const Point p = polar(cx, cy, r, i * kPi / 12); g.disc(p.x, p.y, 1.2f, Black); }
    if (percent <= 0) return;
    const float end = -kPi / 2 + 2 * kPi * std::min(percent, 100) / 100;
    arc(g, cx, cy, r, -kPi / 2, end, 5);
    const Point p = polar(cx, cy, r, end);
    g.disc(p.x, p.y, 6, Black);
    g.disc(p.x, p.y, 2.2f, White);
}

void theme_gear(Gfx &g, float cx, float cy, float r, Ink ink)
{
    for (int i = 0; i < 4; ++i) {
        const Point a = polar(cx, cy, r, i * kPi / 4), b = polar(cx, cy, r, i * kPi / 4 + kPi);
        g.line(a.x, a.y, b.x, b.y, r * .42f, ink);
    }
    g.disc(cx, cy, r * .74f, ink);
    g.disc(cx, cy, r * .32f, ink == Black ? White : Black);
}
