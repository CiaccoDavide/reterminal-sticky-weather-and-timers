#pragma once
#include "gfx.h"
#include "weather.h"

struct Box { int x, y, w, h; };

struct FontSet { const Font *xs, *s, *m, *l, *huge; };
enum class Companion : uint8_t { Sans, Serif, Round };   // for scripts missing in the theme's font

struct Theme {
    FontSet fonts;
    Companion companion;
    bool caps;                   // labels in capitals
    bool dial;                   // chance of rain as a ring instead of a bar
    void (*frame)(Gfx &, const Box &, bool filled);
    void (*tab)(Gfx &, const Box &);                 // background of the current tab
    void (*rule)(Gfx &, int y);                      // divider; uses y - 6 to y + 7
    void (*hair)(Gfx &, int x, int y, int length, bool vertical);
    void (*gauge)(Gfx &, int x, int y, int w, int percent, bool rtl);   // 14 high
    void (*sun)(Gfx &, float cx, float cy, float s);
    void (*cloud)(Gfx &, float x, float y, float s);
};

constexpr int kThemeCount = 7;
extern const Theme kThemes[kThemeCount];

void theme_icon(Gfx &g, const Theme &t, Sky sky, float x, float y, float s);
void theme_dial(Gfx &g, float cx, float cy, float r, int percent);
void theme_gear(Gfx &g, float cx, float cy, float r, Ink ink);
