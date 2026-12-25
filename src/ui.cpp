#include "ui.h"
#include <algorithm>
#include <cstdio>
#include <ctime>
#include "clock_logic.h"
#include "config.h"

namespace {

constexpr int kMargin = 20;
constexpr int kInner = kScreenW - 2 * kMargin;

struct Box { int x, y, w, h; };
bool inside(const Box &b, int x, int y) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; }

// Touch targets, shared by drawing and hit testing.
constexpr Box tab_box(int i) { return {i * 240, 744, 240, 56}; }
constexpr int kRowY = 58, kRowH = 52;
constexpr Box cancel_box(int i) { return {kScreenW - kMargin - 56, kRowY + i * kRowH, 56 + kMargin, kRowH}; }
constexpr Box preset_box(int i) { return {kMargin + (i % 3) * 150, 384 + (i / 3) * 74, 140, 66}; }
constexpr int kAdders[4] = {1, 5, 10, 30};
constexpr Box adder_box(int i) { return {kMargin + i * 112, 600, 104, 58}; }
constexpr Box kReset = {330, 540, 130, 52};
constexpr Box kStart = {kMargin, 668, kInner, 64};

const char *const kDays[] = {"DOM", "LUN", "MAR", "MER", "GIO", "VEN", "SAB"};
const char *const kMonths[] = {"gennaio", "febbraio", "marzo", "aprile", "maggio", "giugno", "luglio",
                               "agosto", "settembre", "ottobre", "novembre", "dicembre"};

struct Point { float x, y; };

// Filled polygon, even-odd rule.
void fill_poly(Gfx &g, const Point *p, int n, Ink ink)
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

void outline(Gfx &g, const Point *p, int n, float thickness)
{
    fill_poly(g, p, n, White);
    for (int i = 0; i < n; ++i) g.line(p[i].x, p[i].y, p[(i + 1) % n].x, p[(i + 1) % n].y, thickness, Black);
}

// Faceted cloud.
void cloud(Gfx &g, float x, float y, float s)
{
    static constexpr Point shape[] = {{.14f, .74f}, {.05f, .64f}, {.05f, .52f}, {.15f, .42f}, {.25f, .42f}, {.25f, .30f},
                                      {.38f, .17f}, {.56f, .17f}, {.69f, .30f}, {.69f, .38f}, {.83f, .38f}, {.94f, .49f},
                                      {.94f, .63f}, {.83f, .74f}};
    constexpr int n = sizeof(shape) / sizeof(shape[0]);
    Point p[n];
    for (int i = 0; i < n; ++i) p[i] = {x + shape[i].x * s, y + shape[i].y * s};
    outline(g, p, n, std::max(2.0f, s * .05f));
}

// Octagonal sun with a solid core.
void sun(Gfx &g, float cx, float cy, float s)
{
    static constexpr float a = .924f, b = .383f, c = .707f;
    static constexpr Point corner[8] = {{a, b}, {b, a}, {-b, a}, {-a, b}, {-a, -b}, {-b, -a}, {b, -a}, {a, -b}};
    static constexpr Point ray[8] = {{1, 0}, {c, c}, {0, 1}, {-c, c}, {-1, 0}, {-c, -c}, {0, -1}, {c, -c}};
    Point ring[8], core[8];
    for (int i = 0; i < 8; ++i) {
        ring[i] = {cx + corner[i].x * s * .24f, cy + corner[i].y * s * .24f};
        core[i] = {cx + corner[i].x * s * .12f, cy + corner[i].y * s * .12f};
        const float far = i % 2 ? .40f : .47f;
        g.line(cx + ray[i].x * s * .33f, cy + ray[i].y * s * .33f, cx + ray[i].x * s * far, cy + ray[i].y * s * far,
               std::max(2.0f, s * .05f), Black);
    }
    outline(g, ring, 8, std::max(2.0f, s * .05f));
    fill_poly(g, core, 8, Black);
}

// Panel with the top left and bottom right corners cut off.
void panel(Gfx &g, int x, int y, int w, int h, int cut, Ink ink)
{
    for (int j = 0; j < h; ++j) {
        const int left = std::max(0, cut - j), right = std::max(0, cut - (h - 1 - j));
        g.rect(x + left, y + j, w - left - right, 1, ink);
    }
}

void panel_frame(Gfx &g, int x, int y, int w, int h, int cut)
{
    panel(g, x, y, w, h, cut, Black);
    panel(g, x + 2, y + 2, w - 4, h - 4, cut - 1, White);
}

// Section line: a solid bar, then a thin rule ending in ticks.
void rule(Gfx &g, int y)
{
    g.rect(kMargin, y - 2, 44, 6, Black);
    g.rect(kMargin + 44, y, kInner - 44, 2, Black);
    for (int i = 0; i < 4; ++i) g.rect(kScreenW - kMargin - 3 - i * 8, y - 4, 3, 5, Black);
}

// Gauge made of separate blocks; at least one is lit above zero.
void gauge(Gfx &g, int x, int y, int blocks, int percent)
{
    const int lit = percent <= 0 ? 0 : std::max(1, (percent * blocks + 50) / 100);
    for (int i = 0; i < blocks; ++i) {
        if (i < lit) g.rect(x + i * 9, y, 6, 14, Black);
        else g.rect(x + i * 9, y + 12, 6, 2, Black);
    }
}

// Capitals, including the accented letters of Italian.
struct Upper {
    char s[64];
    explicit Upper(const char *from)
    {
        size_t i = 0;
        for (; from[i] && i < sizeof(s) - 1; ++i) {
            const uint8_t c = static_cast<uint8_t>(from[i]);
            const bool accented = i && static_cast<uint8_t>(from[i - 1]) == 0xC3 && c >= 0xA0;
            s[i] = static_cast<char>((c >= 'a' && c <= 'z') || accented ? c - 0x20 : c);
        }
        s[i] = 0;
    }
};

void icon(Gfx &g, uint8_t code, float x, float y, float s)
{
    const Sky sky = weather_sky(code);
    const float t = s * .06f;
    switch (sky) {
    case Sky::Clear: sun(g, x + s / 2, y + s / 2, s); return;
    case Sky::Partly: sun(g, x + s * .66f, y + s * .36f, s * .72f); cloud(g, x, y + s * .20f, s * .85f); return;
    case Sky::Cloudy: cloud(g, x, y + s * .08f, s); return;
    case Sky::Fog:
        cloud(g, x + s * .06f, y - s * .06f, s * .88f);
        g.line(x + s * .12f, y + s * .78f, x + s * .88f, y + s * .78f, t, Black);
        g.line(x + s * .24f, y + s * .92f, x + s * .76f, y + s * .92f, t, Black);
        return;
    default: break;
    }
    cloud(g, x + s * .06f, y - s * .08f, s * .88f);
    if (sky == Sky::Storm) {
        g.line(x + s * .55f, y + s * .64f, x + s * .42f, y + s * .80f, t, Black);
        g.line(x + s * .42f, y + s * .80f, x + s * .58f, y + s * .80f, t, Black);
        g.line(x + s * .58f, y + s * .80f, x + s * .46f, y + s * .96f, t, Black);
        return;
    }
    for (int i = 0; i < 3; ++i) {
        const float cx = x + s * (.28f + .22f * i);
        if (sky == Sky::Snow) {
            g.disc(cx, y + s * (i == 1 ? .92f : .78f), s * .05f, Black);
        } else if (sky == Sky::Drizzle) {
            g.line(cx, y + s * .76f, cx - s * .02f, y + s * .82f, t, Black);
        } else {
            g.line(cx + s * .04f, y + s * .74f, cx - s * .05f, y + s * .94f, t, Black);
        }
    }
}

void rain(Gfx &g, int right, int y, uint8_t percent)
{
    char text[8];
    if (percent == kRainUnknown) snprintf(text, sizeof(text), "--"); else snprintf(text, sizeof(text), "%u%%", percent);
    g.text(right, y, text, kFontSmall, Align::Right);
}

void range(char *out, size_t size, const WeatherDay &d) { snprintf(out, size, "%d° / %d°", d.tmax, d.tmin); }

void clock_text(char *out, size_t size, int64_t utc_ms)
{
    const time_t value = static_cast<time_t>(utc_ms / 1000);
    struct tm t;
    localtime_r(&value, &t);
    snprintf(out, size, "%02d:%02d", t.tm_hour, t.tm_min);
}

void header(Gfx &g, const UiState &s)
{
    if (s.clock_valid) {
        char text[48];
        const int32_t d = local_date(s.now_ms / 1000);
        snprintf(text, sizeof(text), "%s %d %s", kDays[date_weekday(d)], static_cast<int>(d % 100),
                 kMonths[d / 100 % 100 - 1]);
        g.text(kMargin, 9, Upper(text).s, kFontBody);
    }
    if (s.battery < 0) return;
    const int x = kScreenW - kMargin - 5 * 9 + 3;
    gauge(g, x, 22, 5, s.battery);
    char text[8];
    snprintf(text, sizeof(text), "%s%d%%", s.external_power ? "+" : "", s.battery);
    g.text(x - 10, 14, text, kFontSmall, Align::Right);
}

void tabs(Gfx &g, Page page)
{
    const char *const names[] = {"METEO", "TIMER"};
    g.rect(0, 742, kScreenW, 2, Black);
    for (int i = 0; i < 2; ++i) {
        const Box b = tab_box(i);
        const bool on = static_cast<int>(page) == i;
        if (on) panel(g, b.x + 6, b.y + 6, b.w - 12, b.h - 12, 14, Black);
        g.text(b.x + b.w / 2, b.y + 9, names[i], kFontBody, Align::Center, on ? White : Black);
    }
}

// Position of the local date in the forecast, or -1.
int find_day(const Weather &w, int32_t date)
{
    for (int i = 0; i < w.count; ++i) if (w.days[i].date == date) return i;
    return -1;
}

void weather_page(Gfx &g, const UiState &s)
{
    const Weather &w = *s.weather;
    const int today = w.updated && s.clock_valid ? find_day(w, local_date(s.now_ms / 1000)) : -1;
    if (today < 0) {
        g.text(kScreenW / 2, 300, "METEO OFFLINE", kFontTitle, Align::Center);
        g.text(kScreenW / 2, 366, "Controlla il Wi-Fi, poi premi OK", kFontBody, Align::Center);
        return;
    }
    char text[48], hour[8];
    icon(g, w.now_code, 28, 62, 124);
    snprintf(text, sizeof(text), "%d°", w.now_temp);
    g.text(kScreenW - kMargin, 40, text, kFontHuge, Align::Right);
    g.text(kMargin, 190, Upper(weather_text(w.now_code)).s, kFontBody);

    clock_text(hour, sizeof(hour), w.updated * 1000);
    const int32_t updated_on = local_date(w.updated);
    if (updated_on == w.days[today].date) snprintf(text, sizeof(text), "AGG %s", hour);
    else snprintf(text, sizeof(text), "AGG %d/%d %s", static_cast<int>(updated_on % 100), static_cast<int>(updated_on / 100 % 100), hour);
    if (s.update_failed) {
        const int tw = Gfx::text_width("NON AGGIORNATO", kFontSmall);
        panel(g, kScreenW - kMargin - tw - 20, 171, tw + 20, 30, 8, Black);
        g.text(kScreenW - kMargin - 10, 172, "NON AGGIORNATO", kFontSmall, Align::Right, White);
        g.text(kScreenW - kMargin, 201, text, kFontSmall, Align::Right);
    } else {
        g.text(kScreenW - kMargin, 194, text, kFontSmall, Align::Right);
    }

    rule(g, 240);
    for (int i = 0; i < 2 && today + i < w.count; ++i) {
        const WeatherDay &d = w.days[today + i];
        const int x = i ? 254 : kMargin;
        g.text(x, 248, i ? "DOMANI" : "OGGI", kFontTitle);
        icon(g, d.code, x, 302, 84);
        g.text(x + 206, 304, "PIOGGIA", kFontSmall, Align::Right);
        rain(g, x + 206, 330, d.rain);
        if (d.rain != kRainUnknown) gauge(g, x + 206 - 10 * 9 + 3, 364, 10, d.rain);
        range(text, sizeof(text), d);
        g.text(x, 390, text, kFontTitle);
    }
    g.rect(239, 258, 2, 180, Black);
    rule(g, 450);

    for (int i = 0; i < 6 && today + 2 + i < w.count; ++i) {
        const WeatherDay &d = w.days[today + 2 + i];
        const int y = 455 + i * 47;
        snprintf(text, sizeof(text), "%s %d", kDays[date_weekday(d.date)], static_cast<int>(d.date % 100));
        g.text(kMargin, y + 5, text, kFontBody);
        icon(g, d.code, 142, y + 3, 42);
        range(text, sizeof(text), d);
        g.text(338, y + 5, text, kFontBody, Align::Right);
        rain(g, kScreenW - kMargin, y + 9, d.rain);
        if (d.rain != kRainUnknown) gauge(g, 352, y + 17, 5, d.rain);
        if (i) g.rect(kMargin, y, kInner, 1, Black);
    }
}

void button(Gfx &g, const Box &b, bool strong)
{
    if (strong) panel(g, b.x, b.y, b.w, b.h, 14, Black);
    else panel_frame(g, b.x, b.y, b.w, b.h, 14);
}

void timers_page(Gfx &g, const UiState &s)
{
    char text[48], hour[8];
    bool any = false;
    for (int i = 0; i < kMaxTimers; ++i) {
        const Timer &t = s.timers->items[i];
        if (t.state == TimerState::Empty) continue;
        any = true;
        const int y = kRowY + i * kRowH;
        const bool expired = t.state == TimerState::Expired;
        const Ink ink = expired ? White : Black;
        if (expired) panel(g, kMargin - 8, y + 2, kInner + 16, kRowH - 4, 12, Black);
        else if (i) g.rect(kMargin, y, kInner, 1, Black);
        g.text(kMargin, y + 7, Upper(t.name).s, kFontBody, Align::Left, ink);
        clock_text(hour, sizeof(hour), t.end_ms);
        if (expired) {
            snprintf(text, sizeof(text), s.clock_valid ? "SCADUTO %s" : "SCADUTO", hour);
            g.text(396, y + 7, text, kFontBody, Align::Right, ink);
        } else {
            if (s.clock_valid) {
                snprintf(text, sizeof(text), "FINE %s", hour);
                g.text(158, y + 12, text, kFontSmall, Align::Left, ink);
            }
            ui_duration(text, sizeof(text), timer_minutes_left(t, s.now_ms));
            g.text(396, y + 7, text, kFontBody, Align::Right, ink);
        }
        const float cx = kScreenW - kMargin - 24, cy = y + kRowH / 2.0f;
        g.line(cx - 9, cy - 9, cx + 9, cy + 9, 4, ink);
        g.line(cx - 9, cy + 9, cx + 9, cy - 9, 4, ink);
    }
    if (!any) g.text(kScreenW / 2, 190, "NESSUN TIMER", kFontTitle, Align::Center);
    rule(g, 375);

    for (int i = 0; i < 6; ++i) {
        const Box b = preset_box(i);
        button(g, b, false);
        g.text(b.x + b.w / 2, b.y + 1, Upper(kPresets[i].name).s, kFontBody, Align::Center);
        ui_duration(text, sizeof(text), kPresets[i].minutes);
        g.text(b.x + b.w / 2, b.y + 34, text, kFontSmall, Align::Center);
    }
    ui_duration(text, sizeof(text), s.draft_minutes);
    g.text(kMargin, 540, text, kFontTitle);
    if (s.draft_minutes) g.text(kReset.x + kReset.w, kReset.y + 9, "AZZERA", kFontBody, Align::Right);
    for (int i = 0; i < 4; ++i) {
        const Box b = adder_box(i);
        button(g, b, false);
        snprintf(text, sizeof(text), "+%d", kAdders[i]);
        g.text(b.x + b.w / 2, b.y + 11, text, kFontBody, Align::Center);
    }
    const bool ready = s.draft_minutes > 0 || s.ringing;
    button(g, kStart, ready);
    g.text(kScreenW / 2, kStart.y + 13, s.ringing ? "FERMA SUONO" : "AVVIA", kFontBody, Align::Center, ready ? White : Black);
}

}  // namespace

void ui_duration(char *out, size_t size, int minutes)
{
    if (minutes < 60) snprintf(out, size, "%d min", minutes);
    else if (minutes % 60) snprintf(out, size, "%dh %dm", minutes / 60, minutes % 60);
    else snprintf(out, size, "%d h", minutes / 60);
}

void ui_draw(Gfx &g, const UiState &s)
{
    g.clear();
    header(g, s);
    if (s.page == Page::Weather) weather_page(g, s); else timers_page(g, s);
    tabs(g, s.page);
}

void ui_draw_low_battery(Gfx &g)
{
    g.clear();
    panel_frame(g, 145, 290, 190, 100, 20);
    g.rect(172, 312, 16, 56, Black);
    for (int i = 1; i < 6; ++i) g.rect(172 + i * 24, 364, 16, 4, Black);
    g.text(kScreenW / 2, 420, "BATTERIA SCARICA", kFontTitle, Align::Center);
    g.text(kScreenW / 2, 490, "Collega il cavo e premi un tasto", kFontBody, Align::Center);
}

UiHit ui_hit(const UiState &s, int x, int y)
{
    if (inside(tab_box(0), x, y)) return {UiAction::ShowWeather, 0};
    if (inside(tab_box(1), x, y)) return {UiAction::ShowTimers, 0};
    if (s.page != Page::Timers) return {UiAction::None, 0};
    for (int i = 0; i < kMaxTimers; ++i)
        if (s.timers->items[i].state != TimerState::Empty && inside(cancel_box(i), x, y)) return {UiAction::CancelTimer, i};
    for (int i = 0; i < 6; ++i) if (inside(preset_box(i), x, y)) return {UiAction::AddPreset, i};
    for (int i = 0; i < 4; ++i) if (inside(adder_box(i), x, y)) return {UiAction::AddMinutes, kAdders[i]};
    if (s.draft_minutes && inside(kReset, x, y)) return {UiAction::ResetDraft, 0};
    if (s.draft_minutes && inside(kStart, x, y)) return {UiAction::StartDraft, 0};
    return {UiAction::None, 0};
}
