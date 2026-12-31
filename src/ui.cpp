#include "ui.h"
#include <algorithm>
#include <cstdio>
#include <ctime>
#include "clock_logic.h"
#include "config.h"

#define FONTS(n) extern const Font kFont##n##XS, kFont##n##S, kFont##n##M, kFont##n##L;
FONTS(SansJa) FONTS(SerifJa) FONTS(RoundJa) FONTS(SansZh) FONTS(SerifZh) FONTS(SansAr) FONTS(SerifAr)
#define ROLES(n) {&kFont##n##XS, &kFont##n##S, &kFont##n##M, &kFont##n##L}

namespace {

constexpr int kMargin = 20;
constexpr int kInner = kScreenW - 2 * kMargin;

bool inside(const Box &b, int x, int y) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; }

// Touch targets, shared by drawing and hit testing. Mirrored for right-to-left languages.
constexpr Box kTabs[3] = {{0, 744, 200, 56}, {200, 744, 200, 56}, {400, 744, 80, 56}};
constexpr int kRowY = 58, kRowH = 52;
constexpr Box cancel_box(int i) { return {kScreenW - kMargin - 56, kRowY + i * kRowH, 56 + kMargin, kRowH}; }
constexpr Box preset_box(int i) { return {kMargin + (i % 3) * 150, 384 + (i / 3) * 74, 140, 66}; }
constexpr int kAdders[4] = {1, 5, 10, 30};
constexpr Box adder_box(int i) { return {kMargin + i * 112, 600, 104, 58}; }
constexpr Box kReset = {330, 540, 130, 52};
constexpr Box kStart = {kMargin, 668, kInner, 64};
// Settings: seven themes and the light/dark switch, then the languages.
constexpr Box theme_box(int i) { return {kMargin + (i % 2) * 226, 84 + (i / 2) * 50, 214, 44}; }
constexpr Box language_box(int i) { return {kMargin + (i % 2) * 226, 322 + (i / 2) * 59, 214, 52}; }
static_assert(language_box(kLanguageCount - 1).y + 52 <= 738, "too many languages for the settings page");

enum Role { XS, S, M, L };
const Font *const kJapanese[3][4] = {ROLES(SansJa), ROLES(SerifJa), ROLES(RoundJa)};
const Font *const kChinese[3][4] = {ROLES(SansZh), ROLES(SerifZh), ROLES(SansZh)};
const Font *const kArabic[3][4] = {ROLES(SansAr), ROLES(SerifAr), ROLES(SansAr)};

// Everything needed to put text on a page in one theme and language.
struct Pen {
    Gfx &g;
    const Theme &th;
    const Language &la;
    bool rtl, chinese;

    Pen(Gfx &gfx, const Prefs &p)
        : g(gfx), th(kThemes[p.theme]), la(kLanguages[p.language]), rtl(la.rtl), chinese(p.language == language_index("zh-Hans")) {}

    Face face(int role) const
    {
        const Font *const own[4] = {th.fonts.xs, th.fonts.s, th.fonts.m, th.fonts.l};
        const int c = static_cast<int>(th.companion);
        const Font *ja = kJapanese[c][role], *zh = kChinese[c][role];
        // Shared characters differ slightly between Japanese and Chinese.
        return {{own[role], chinese ? zh : ja, chinese ? ja : zh, kArabic[c][role]}};
    }

    // Largest size up to `role` at which both labels fit, so that they match.
    int common(Text a, Text b, int role, int room) const
    {
        for (; role > XS; --role) {
            int widest = 0;
            for (Text key : {a, b}) {
                char caps[96];
                const char *s = la[key];
                if (th.caps) { lang_upper(caps, sizeof(caps), s); s = caps; }
                widest = std::max(widest, Gfx::text_width(s, face(role)));
            }
            if (widest <= room) break;
        }
        return role;
    }

    Box place(Box b) const { if (rtl) b.x = kScreenW - b.x - b.w; return b; }

    // Text in at most `room` pixels: steps down in size, on the same baseline.
    // Returns the width. x is mirrored for right-to-left languages.
    int text(int x, int y, const char *s, int role, int room, Align align = Align::Left, Ink ink = Black, bool label = true) const
    {
        char caps[96];
        if (th.caps && label) { lang_upper(caps, sizeof(caps), s); s = caps; }
        const int baseline = face(role).chain[0]->baseline;
        while (role > XS && Gfx::text_width(s, face(role)) > room) --role;
        const Face f = face(role);
        if (Gfx::text_width(s, f) > room) ++g_text_audit.overflow;
        if (rtl) {
            x = kScreenW - x;
            align = align == Align::Left ? Align::Right : align == Align::Right ? Align::Left : align;
        }
        return g.text(x, y + baseline - f.chain[0]->baseline, s, f, align, ink);
    }

    int text(int x, int y, Text key, int role, int room, Align align = Align::Left, Ink ink = Black) const
    {
        return text(x, y, la[key], role, room, align, ink);
    }

    void frame(const Box &b, bool filled) const { th.frame(g, place(b), filled); }
    void hair(int x, int y, int length, bool vertical = false) const
    {
        th.hair(g, rtl ? kScreenW - x - (vertical ? 2 : length) : x, y, length, vertical);
    }
    void gauge(int x, int y, int w, int percent) const { th.gauge(g, rtl ? kScreenW - x - w : x, y, w, percent, rtl); }
    void icon(uint8_t code, bool night, int x, int y, int s) const { theme_icon(g, th, weather_sky(code), night, rtl ? kScreenW - x - s : x, y, s); }
};

struct Number {
    char s[12];
    explicit Number(int v) { snprintf(s, sizeof(s), "%d", v); }
};

void duration(char *out, size_t size, const Language &la, int minutes)
{
    const Number n(minutes < 60 ? minutes : minutes / 60), m(minutes % 60);
    Marks k;
    k.n = k.h = n.s;
    k.m = m.s;
    lang_expand(out, size, la[minutes < 60 ? Text::Min : minutes % 60 ? Text::HoursMin : Text::Hours], k);
}

void date_text(char *out, size_t size, const Language &la, const char *pattern, int32_t date)
{
    const Number d(date % 100), o(date / 100 % 100);
    Marks k;
    k.d = d.s;
    k.w = la.days[date_weekday(date)];
    k.o = pattern == la.short_date ? o.s : la.months[date / 100 % 100 - 1];
    lang_expand(out, size, pattern, k);
}

void clock_text(char *out, size_t size, int64_t utc_ms)
{
    const time_t value = static_cast<time_t>(utc_ms / 1000);
    struct tm t;
    localtime_r(&value, &t);
    snprintf(out, size, "%02d:%02d", t.tm_hour, t.tm_min);
}

void with_time(char *out, size_t size, const char *pattern, const char *time)
{
    Marks k;
    k.t = time;
    lang_expand(out, size, pattern, k);
}

// High / low, in reading order.
void range(char *out, size_t size, const WeatherDay &d, bool rtl)
{
    snprintf(out, size, "%d° / %d°", rtl ? d.tmin : d.tmax, rtl ? d.tmax : d.tmin);
}

void percent(char *out, size_t size, uint8_t value)
{
    if (value == kRainUnknown) snprintf(out, size, "--"); else snprintf(out, size, "%u%%", value);
}

void header(const Pen &p, const UiState &s)
{
    char text[64];
    if (s.clock_valid) {
        date_text(text, sizeof(text), p.la, p.la.date, local_date(s.now_ms / 1000));
        p.text(kMargin, 9, text, M, 312);
    }
    if (s.battery < 0) return;
    p.gauge(kScreenW - kMargin - 42, 22, 42, s.battery);
    snprintf(text, sizeof(text), "%s%d%%", s.external_power ? "+" : "", s.battery);
    p.text(kScreenW - kMargin - 52, 14, text, S, 70, Align::Right);
}

void tabs(const Pen &p, Page page)
{
    p.g.rect(0, 742, kScreenW, 2, Black);
    for (int i = 0; i < 3; ++i) {
        const Box &b = kTabs[i];
        const bool on = static_cast<int>(page) == i;
        if (on) p.th.tab(p.g, p.place(b));
        if (i < 2) {
            p.text(b.x + b.w / 2, b.y + 9, i ? Text::Timers : Text::Weather, M, b.w - 36, Align::Center, on ? White : Black);
        } else {
            const Box q = p.place(b);
            theme_gear(p.g, q.x + q.w / 2.0f, q.y + q.h / 2.0f, 13, on ? White : Black);
        }
    }
}

// Position of the local date in the forecast, or -1.
int find_day(const Weather &w, int32_t date)
{
    for (int i = 0; i < w.count; ++i) if (w.days[i].date == date) return i;
    return -1;
}

constexpr int kDayY[2] = {211, 355};
constexpr int kColumns = 8, kColumnW = kInner / kColumns, kHoursPerColumn = 2;
constexpr int kTomorrowFrom = 8;       // first hour shown
constexpr int kBarH = 16;

// UTC seconds of an hour of a local date.
int64_t local_time(int32_t date, int hour)
{
    struct tm t = {};
    t.tm_year = date / 10000 - 1900;
    t.tm_mon = date / 100 % 100 - 1;
    t.tm_mday = date % 100;
    t.tm_hour = hour;
    t.tm_isdst = -1;
    return mktime(&t);
}

// One day: high, low and rain, then 16 hours from `from`, with a column every
// two hours and a rain bar every hour.
void day_block(const Pen &p, const Weather &w, int day, int y, Text title, int64_t from)
{
    const WeatherDay &d = w.days[day];
    char text[24];
    const int role = p.common(Text::Today, Text::Tomorrow, M, 163);
    p.text(kMargin, y + p.face(M).chain[0]->baseline - p.face(role).chain[0]->baseline, title, role, 163);
    range(text, sizeof(text), d, p.rtl);
    p.text(250, y, text, M, 130, Align::Center);
    percent(text, sizeof(text), d.rain);
    const int used = p.text(kScreenW - kMargin, y + 4, text, S, 62, Align::Right);
    p.text(kScreenW - kMargin - used - 8, y + 4, Text::Rain, S, 142 - used - 8, Align::Right);

    const int64_t first = from >= w.first_hour ? (from - w.first_hour) / 3600 : -1;
    if (first < 0 || first >= w.hour_count) {          // no hours that far: the whole day instead
        p.icon(d.code, false, kScreenW / 2 - 42, y + 44, 84);
        return;
    }
    const int bottom = y + 133;
    for (int i = 0; i < kColumns * kHoursPerColumn && first + i < w.hour_count; ++i) {
        const WeatherHour &h = w.hours[first + i];
        const int x = kMargin + i / kHoursPerColumn * kColumnW;
        if (i % kHoursPerColumn == 0) {
            const int middle = x + kColumnW / 2;
            clock_text(text, sizeof(text), (w.first_hour + (first + i) * 3600) * 1000);
            text[2] = 0;                               // the hour alone
            p.text(middle, y + 35, text, XS, kColumnW - 4, Align::Center);
            p.icon(h.code, h.night, middle - 17, y + 58, 34);
            snprintf(text, sizeof(text), "%d°", h.temp);
            p.text(middle, y + 91, text, S, kColumnW - 2, Align::Center);
        }
        const int w_bar = kColumnW / kHoursPerColumn - 5;
        const int bar_x = x + 2 + i % kHoursPerColumn * (w_bar + 5);
        const int tall = h.rain == kRainUnknown ? 0 : (h.rain * kBarH + 50) / 100;
        p.g.rect(p.rtl ? kScreenW - bar_x - w_bar : bar_x, bottom - tall, w_bar, tall + 1, Black);
    }
}

void weather_page(const Pen &p, const UiState &s)
{
    const Weather &w = *s.weather;
    const int today = w.updated && s.clock_valid ? find_day(w, local_date(s.now_ms / 1000)) : -1;
    if (today < 0 && w.updated && !s.update_failed) {          // older than the days it covers
        p.text(kScreenW / 2, 300, Text::NotUpdated, L, kInner, Align::Center);
        p.text(kScreenW / 2, 366, p.la[Text::PressOk], M, kInner, Align::Center, Black, false);
        return;
    }
    if (today < 0) {
        p.text(kScreenW / 2, 300, Text::Offline, L, kInner, Align::Center);
        // Hints stay in small letters, for easier reading.
        p.text(kScreenW / 2, 366, p.la[Text::OfflineHint], M, kInner, Align::Center, Black, false);
        return;
    }
    char text[64], hour[24], stamp[48];
    p.icon(w.now_code, w.now_night, 28, 50, 104);
    snprintf(text, sizeof(text), "%d°", w.now_temp);
    const Face huge = {{p.th.fonts.huge}};
    if (Gfx::text_width(text, huge) > 300) ++g_text_audit.overflow;
    p.g.text(p.rtl ? kMargin : kScreenW - kMargin, 24, text, huge, p.rtl ? Align::Left : Align::Right);

    clock_text(hour, sizeof(hour), w.updated * 1000);
    char day[24];
    date_text(day, sizeof(day), p.la, p.la.short_date, local_date(w.updated));
    snprintf(stamp, sizeof(stamp), "%s %s", p.rtl ? hour : day, p.rtl ? day : hour);
    with_time(text, sizeof(text), p.la[Text::Updated], stamp);
    int used = 0;
    if (s.update_failed) {
        const Box alert = {kScreenW - kMargin - 206, 152, 206, 25};
        p.frame(alert, true);
        p.text(alert.x + alert.w / 2, alert.y - 1, Text::NotUpdated, S, alert.w - 28, Align::Center, White);
        p.text(kScreenW - kMargin, 173, text, S, 206, Align::Right);
        used = 206;
    } else {
        used = p.text(kScreenW - kMargin, 166, text, S, 230, Align::Right);
    }
    p.text(kMargin, 162, p.la.sky[static_cast<int>(weather_sky(w.now_code))], M, kInner - used - 14);

    p.th.rule(p.g, 206);
    // Today from the current hour on, tomorrow from the morning.
    day_block(p, w, today, kDayY[0], Text::Today, s.now_ms / 1000);
    if (today + 1 < w.count) {
        p.hair(kMargin, kDayY[1] - 4, kInner);
        day_block(p, w, today + 1, kDayY[1], Text::Tomorrow, local_time(w.days[today + 1].date, kTomorrowFrom));
    }
    p.th.rule(p.g, 498);

    for (int i = 0; i < 6 && today + 2 + i < w.count; ++i) {
        const WeatherDay &d = w.days[today + 2 + i];
        const int y = 503 + i * 39;
        date_text(text, sizeof(text), p.la, p.la.row, d.date);
        p.text(kMargin, y + 1, text, M, 118);
        p.icon(d.code, false, 144, y + 2, 36);
        range(text, sizeof(text), d, p.rtl);
        p.text(338, y + 1, text, M, 150, Align::Right);
        percent(text, sizeof(text), d.rain);
        p.text(kScreenW - kMargin, y + 5, text, S, 62, Align::Right);
        if (d.rain != kRainUnknown) p.gauge(352, y + 13, 42, d.rain);
        if (i) p.hair(kMargin, y, kInner);
    }
}

const char *preset_name(const Pen &p, int i) { return *kPresets[i].name ? kPresets[i].name : p.la.presets[i]; }

void timers_page(const Pen &p, const UiState &s)
{
    char text[64], hour[8];
    bool any = false;
    for (int i = 0; i < kMaxTimers; ++i) {
        const Timer &t = s.timers->items[i];
        if (t.state == TimerState::Empty) continue;
        any = true;
        const int y = kRowY + i * kRowH;
        const bool expired = t.state == TimerState::Expired;
        const Ink ink = expired ? White : Black;
        if (expired) p.frame({kMargin - 10, y + 2, kInner + 20, kRowH - 4}, true);
        else if (i) p.hair(kMargin, y, kInner);
        if (t.preset == kCustomTimer) duration(text, sizeof(text), p.la, t.minutes);
        const int name = p.text(kMargin + (expired ? 6 : 0), y + 7, t.preset == kCustomTimer ? text : preset_name(p, t.preset), M, 132, Align::Left, ink);
        clock_text(hour, sizeof(hour), t.end_ms);
        if (expired) {
            with_time(text, sizeof(text), p.la[Text::Done], s.clock_valid ? hour : "");
            p.text(396, y + 7, text, M, 360 - name, Align::Right, ink);
        } else {
            if (s.clock_valid) {
                with_time(text, sizeof(text), p.la[Text::Ends], hour);
                p.text(158, y + 12, text, S, 118);
            }
            duration(text, sizeof(text), p.la, timer_minutes_left(t, s.now_ms));
            p.text(396, y + 7, text, M, 114, Align::Right, ink, false);
        }
        const float cx = p.rtl ? kMargin + 24 : kScreenW - kMargin - 24, cy = y + kRowH / 2.0f;
        p.g.line(cx - 9, cy - 9, cx + 9, cy + 9, 4, ink);
        p.g.line(cx - 9, cy + 9, cx + 9, cy - 9, 4, ink);
    }
    if (!any) p.text(kScreenW / 2, 190, Text::NoTimers, L, kInner, Align::Center);
    p.th.rule(p.g, 375);

    for (int i = 0; i < 6; ++i) {
        const Box b = preset_box(i);
        p.frame(b, false);
        p.text(b.x + b.w / 2, b.y + (p.rtl ? -2 : 3), preset_name(p, i), M, b.w - 16, Align::Center);
        duration(text, sizeof(text), p.la, kPresets[i].minutes);
        p.text(b.x + b.w / 2, b.y + (p.rtl ? 32 : 34), text, S, b.w - 34, Align::Center, Black, false);
    }
    duration(text, sizeof(text), p.la, s.draft_minutes);
    p.text(kMargin, 540, text, L, 290, Align::Left, Black, false);
    if (s.draft_minutes) p.text(kReset.x + kReset.w, kReset.y + 9, Text::Reset, M, kReset.w, Align::Right);
    for (int i = 0; i < 4; ++i) {
        const Box b = adder_box(i);
        p.frame(b, false);
        snprintf(text, sizeof(text), "+%d", kAdders[i]);
        p.text(b.x + b.w / 2, b.y + 11, text, M, b.w - 20, Align::Center);
    }
    const bool ready = s.draft_minutes > 0 || s.ringing;
    p.frame(kStart, ready);
    p.text(kScreenW / 2, kStart.y + 13, s.ringing ? Text::Stop : Text::Start, M, kInner - 60, Align::Center, ready ? White : Black);
}

void settings_page(Gfx &g, const Pen &p, const UiState &s)
{
    p.text(kMargin, 45, Text::Theme, M, kInner);
    for (int i = 0; i <= kThemeCount; ++i) {
        const Box b = theme_box(i);
        const bool is_switch = i == kThemeCount;
        // Each theme is shown in its own font and frame.
        const Pen q(g, {is_switch ? s.prefs.theme : static_cast<uint8_t>(i), s.prefs.language, 0});
        const bool on = i == s.prefs.theme;
        q.frame(b, on);
        if (!is_switch) {
            q.text(b.x + b.w / 2, b.y + 4, p.la.themes[i], M, b.w - 36, Align::Center, on ? White : Black);
            continue;
        }
        // A half-filled disc, and the mode a tap switches to.
        const int cx = p.rtl ? kScreenW - (b.x + 34) : b.x + 34, cy = b.y + b.h / 2;
        g.disc(cx, cy, 10, Black);
        for (int dy = -8; dy <= 8; ++dy) for (int dx = 1; dx <= 8; ++dx) if (dx * dx + dy * dy <= 64) g.pixel(cx + dx, cy + dy, White);
        q.text(b.x + b.w / 2 + 16, b.y + 4, s.prefs.dark ? Text::Light : Text::Dark, M, b.w - 90, Align::Center);
    }
    p.text(kMargin, 280, Text::Language, M, kInner);
    for (int i = 0; i < kLanguageCount; ++i) {
        const Box b = language_box(i);
        const Pen q(g, {s.prefs.theme, static_cast<uint8_t>(i), 0});
        const bool on = i == s.prefs.language;
        p.frame(b, on);
        q.text(q.rtl != p.rtl ? kScreenW - (b.x + b.w / 2) : b.x + b.w / 2, b.y + 8, kLanguages[i].name, M, b.w - 36,
               Align::Center, on ? White : Black, false);
    }
}

}  // namespace

Prefs prefs_default() { return {kDefaultTheme, language_index(kDefaultLanguage), kInvertColors}; }

bool prefs_valid(const Prefs &p) { return p.theme < kThemeCount && p.language < kLanguageCount && p.dark <= 1; }

void ui_draw(Gfx &g, const UiState &s)
{
    const Pen p(g, s.prefs);
    g.clear();
    header(p, s);
    switch (s.page) {
    case Page::Weather: weather_page(p, s); break;
    case Page::Timers: timers_page(p, s); break;
    case Page::Settings: settings_page(g, p, s); break;
    }
    tabs(p, s.page);
}

void ui_draw_low_battery(Gfx &g, const Prefs &prefs)
{
    const Pen p(g, prefs);
    g.clear();
    p.frame({145, 290, 190, 100}, false);
    g.rect(172, 312, 16, 56, Black);
    for (int i = 1; i < 6; ++i) g.rect(172 + i * 24, 364, 16, 4, Black);
    p.text(kScreenW / 2, 420, Text::Low, L, kInner, Align::Center);
    p.text(kScreenW / 2, 490, p.la[Text::LowHint], M, kInner + 20, Align::Center, Black, false);
}

UiHit ui_hit(const UiState &s, int x, int y)
{
    if (kLanguages[s.prefs.language].rtl) x = kScreenW - 1 - x;
    if (inside(kTabs[0], x, y)) return {UiAction::ShowWeather, 0};
    if (inside(kTabs[1], x, y)) return {UiAction::ShowTimers, 0};
    if (inside(kTabs[2], x, y)) return {UiAction::ShowSettings, 0};
    if (s.page == Page::Settings) {
        for (int i = 0; i < kThemeCount; ++i) if (inside(theme_box(i), x, y)) return {UiAction::SetTheme, i};
        if (inside(theme_box(kThemeCount), x, y)) return {UiAction::ToggleDark, 0};
        for (int i = 0; i < kLanguageCount; ++i) if (inside(language_box(i), x, y)) return {UiAction::SetLanguage, i};
        return {UiAction::None, 0};
    }
    if (s.page != Page::Timers) return {UiAction::None, 0};
    for (int i = 0; i < kMaxTimers; ++i)
        if (s.timers->items[i].state != TimerState::Empty && inside(cancel_box(i), x, y)) return {UiAction::CancelTimer, i};
    for (int i = 0; i < 6; ++i) if (inside(preset_box(i), x, y)) return {UiAction::AddPreset, i};
    for (int i = 0; i < 4; ++i) if (inside(adder_box(i), x, y)) return {UiAction::AddMinutes, kAdders[i]};
    if (s.draft_minutes && inside(kReset, x, y)) return {UiAction::ResetDraft, 0};
    if (s.draft_minutes && inside(kStart, x, y)) return {UiAction::StartDraft, 0};
    return {UiAction::None, 0};
}
