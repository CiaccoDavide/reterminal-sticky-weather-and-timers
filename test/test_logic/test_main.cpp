#include <unity.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <sys/stat.h>
#include "clock_logic.h"
#include "config.h"
#include "timers.h"
#include "ui.h"
#include "weather.h"

void setUp() { setenv("TZ", kTimezone, 1); tzset(); }
void tearDown() {}


// --- timers ---
static void test_timers_sort_and_expire_together()
{
    TimerList l = {};
    TEST_ASSERT_EQUAL(-1, timers_next_end(l));
    timers_add(l, kCustomTimer, 5, 3000); timers_add(l, kCustomTimer, 5, 1000); timers_add(l, kCustomTimer, 5, 1000);
    TEST_ASSERT_EQUAL(1000, timers_next_end(l));
    TEST_ASSERT_EQUAL(0, timers_expire(l, 999));
    TEST_ASSERT_EQUAL(2, timers_expire(l, 1000));
    TEST_ASSERT_EQUAL(0, timers_expire(l, 1000));      // rings once
    TEST_ASSERT_EQUAL(1, timers_running(l));
    TEST_ASSERT_EQUAL(3000, l.items[0].end_ms);
}
static void test_timers_full_list()
{
    TimerList l = {};
    for (int i = 0; i < kMaxTimers; ++i) TEST_ASSERT_TRUE(timers_add(l, kCustomTimer, 5, 1000 * (i + 1)));
    TEST_ASSERT_FALSE(timers_add(l, kCustomTimer, 5, 1));
    timers_expire(l, 2000);
    TEST_ASSERT_TRUE(timers_add(l, kCustomTimer, 5, 9000));        // replaces the oldest expired
    int expired_end = 0;
    for (auto &t : l.items) if (t.state == TimerState::Expired) expired_end = t.end_ms;
    TEST_ASSERT_EQUAL(2000, expired_end);
}
static void test_timers_cancel_shift_purge()
{
    TimerList l = {};
    timers_add(l, kCustomTimer, 5, 1000); timers_add(l, kCustomTimer, 5, 2000);
    timers_remove(l, 0); timers_remove(l, 99);
    TEST_ASSERT_EQUAL(2000, timers_next_end(l));
    timers_shift(l, 500);
    TEST_ASSERT_EQUAL(2500, timers_next_end(l));
    timers_expire(l, 2500);
    TEST_ASSERT_FALSE(timers_purge(l, 3000, 1000));
    TEST_ASSERT_TRUE(timers_purge(l, 4000, 1000));
    TEST_ASSERT_TRUE(l.items[0].state == TimerState::Empty);
}
static void test_minutes_left()
{
    Timer t = {600000, TimerState::Running, kCustomTimer, 10};
    TEST_ASSERT_EQUAL(10, timer_minutes_left(t, 0));
    TEST_ASSERT_EQUAL(10, timer_minutes_left(t, 1));
    TEST_ASSERT_EQUAL(1, timer_minutes_left(t, 599999));
    TEST_ASSERT_EQUAL(0, timer_minutes_left(t, 700000));
}
static void test_timers_reload_and_corruption()
{
    TimerList l = {};
    timers_add(l, kCustomTimer, 5, 5000);
    TimerList copy; memcpy(&copy, &l, sizeof(l));      // what flash storage does
    timers_sanitize(copy);
    TEST_ASSERT_EQUAL(1, timers_expire(copy, 9000));   // ended while the device was off
    memset(&copy, 0xFF, sizeof(copy));
    timers_sanitize(copy);
    TEST_ASSERT_EQUAL(0, timers_running(copy));
    l.items[0].preset = 77;
    timers_sanitize(l);
    TEST_ASSERT_EQUAL(kCustomTimer, l.items[0].preset);
}

// --- clock ---
static void test_reconcile()
{
    TEST_ASSERT_EQUAL(5000, clock_reconcile_ms(4200, 5));
    TEST_ASSERT_EQUAL(5400, clock_reconcile_ms(5400, 5));
    TEST_ASSERT_EQUAL(5999, clock_reconcile_ms(6300, 5));
}
static void test_daylight_saving_day_change()
{
    // Midnight is 23:00 UTC in winter and 22:00 UTC in summer.
    TEST_ASSERT_EQUAL(20270327, local_date(utc_from_civil(2027, 3, 27, 22, 59, 59)));
    TEST_ASSERT_EQUAL(20270328, local_date(utc_from_civil(2027, 3, 27, 23, 0, 0)));
    TEST_ASSERT_EQUAL(20270328, local_date(utc_from_civil(2027, 3, 28, 21, 59, 59)));
    TEST_ASSERT_EQUAL(20270329, local_date(utc_from_civil(2027, 3, 28, 22, 0, 0)));
    TEST_ASSERT_EQUAL(20271031, local_date(utc_from_civil(2027, 10, 31, 22, 59, 59)));
    TEST_ASSERT_EQUAL(20271101, local_date(utc_from_civil(2027, 10, 31, 23, 0, 0)));
}
static void test_dates()
{
    TEST_ASSERT_EQUAL(20261226, local_date(utc_from_civil(2026, 12, 25, 23, 30, 0)));
    TEST_ASSERT_EQUAL(20270101, date_add(20261231, 1));
    TEST_ASSERT_EQUAL(20280229, date_add(20280228, 1));
    TEST_ASSERT_EQUAL(5, date_weekday(20261225));                  // a Friday
}

// --- weather ---
static const char *kReply =
    "{\"current\":{\"temperature_2m\":-0.4,\"weather_code\":1},\"daily\":{"
    "\"time\":[\"2026-12-25\",\"2026-12-26\",\"2026-12-27\",\"2026-12-28\",\"2026-12-29\",\"2026-12-30\",\"2026-12-31\",\"2027-01-01\",\"2027-01-02\",\"2027-01-03\"],"
    "\"weather_code\":[45,2,61,3,75,95,51,0,3,null],"
    "\"temperature_2m_max\":[9.8,7.1,3.4,9.1,-6.0,-3.8,6.0,6.9,5,null],"
    "\"temperature_2m_min\":[-0.0,1.0,-0.1,0.4,-12.0,-10.0,1.1,-1.2,1,null],"
    "\"precipitation_probability_max\":[0,5,100,23,90,57,60,null,3,null]}}";
static void test_weather_good()
{
    Weather w = {};
    TEST_ASSERT_TRUE(weather_parse(kReply, 77, w));
    TEST_ASSERT_EQUAL(9, w.count);                                 // stops at the nulls
    TEST_ASSERT_EQUAL(77, w.updated);
    TEST_ASSERT_EQUAL(0, w.now_temp);
    TEST_ASSERT_EQUAL(10, w.days[0].tmax);
    TEST_ASSERT_EQUAL(-12, w.days[4].tmin);
    TEST_ASSERT_EQUAL(kRainUnknown, w.days[7].rain);
    TEST_ASSERT_EQUAL(20270101, w.days[7].date);
}
// The clocks go back in the middle of these hours: local 02:00 comes twice.
static std::string hourly_reply(int hours, int broken)
{
    std::string time, temp, code, rain, day;
    for (int i = 0; i < hours; ++i) {
        const char *sep = i ? "," : "";
        char at[32]; snprintf(at, sizeof(at), "\"2027-10-%02dT%02d:00\"", 30 + (i + 22) / 24, (i + 22) % 24);
        time += std::string(sep) + at; temp += sep + std::string(i == broken ? "null" : std::to_string(i % 40) + ".4");
        code += sep + std::to_string(i % 4); rain += sep + std::string(i == 1 ? "null" : std::to_string(i)); day += sep + std::string(i < 9 ? "0" : "1");
    }
    return "{\"utc_offset_seconds\":7200,\"hourly\":{\"time\":[" + time + "],\"temperature_2m\":[" + temp + "],\"weather_code\":[" + code +
           "],\"precipitation_probability\":[" + rain + "],\"is_day\":[" + day + "]}," + (kReply + 1);
}
static void test_weather_hours()
{
    Weather w = {};
    TEST_ASSERT_TRUE(weather_parse(hourly_reply(20, -1).c_str(), 77, w));
    TEST_ASSERT_EQUAL(20, w.hour_count);
    TEST_ASSERT_EQUAL(utc_from_civil(2027, 10, 30, 20, 0, 0), w.first_hour);
    TEST_ASSERT_EQUAL(19, w.hours[19].temp); TEST_ASSERT_EQUAL(3, w.hours[19].code); TEST_ASSERT_EQUAL(19, w.hours[19].rain);
    TEST_ASSERT_EQUAL(kRainUnknown, w.hours[1].rain);
    TEST_ASSERT_TRUE(w.hours[8].night); TEST_ASSERT_FALSE(w.hours[9].night);
    TEST_ASSERT_TRUE(weather_parse(hourly_reply(100, -1).c_str(), 77, w)); TEST_ASSERT_EQUAL(kForecastHours, w.hour_count);
    TEST_ASSERT_TRUE(weather_parse(hourly_reply(20, 5).c_str(), 77, w)); TEST_ASSERT_EQUAL(5, w.hour_count);   // stops at the gap
    TEST_ASSERT_TRUE(weather_parse(kReply, 77, w)); TEST_ASSERT_EQUAL(0, w.hour_count);                        // days alone are fine
}
static void test_weather_bad_keeps_old()
{
    Weather w = {}; w.updated = 5;
    const std::string cut(kReply, 300);
    for (const char *bad : {"", "null", "[]", "{}", "{\"error\":true}", "{\"current\":{\"temperature_2m\":1,\"weather_code\":1}}",
                            "{\"current\":{\"temperature_2m\":\"x\",\"weather_code\":1}}", cut.c_str()})
        TEST_ASSERT_FALSE(weather_parse(bad, 9, w));
    TEST_ASSERT_EQUAL(5, w.updated);
}

// --- screens ---
static uint8_t frame[kFrameBytes];
static void save(const Gfx &g, const char *name)
{
    mkdir("preview", 0755);
    FILE *f = fopen((std::string("preview/") + name + ".pgm").c_str(), "wb");
    fprintf(f, "P5 %d %d 255\n", kScreenW, kScreenH);
    for (int y = 0; y < kScreenH; ++y) for (int x = 0; x < kScreenW; ++x) fputc(g.is_black(x, y) ? 25 : 232, f);
    fclose(f);
}
static const int64_t kNow = utc_from_civil(2027, 4, 14, 10, 0, 0);
static const char *kNice =
    "{\"current\":{\"temperature_2m\":18.2,\"weather_code\":2},\"daily\":{"
    "\"time\":[\"2027-04-14\",\"2027-04-15\",\"2027-04-16\",\"2027-04-17\",\"2027-04-18\",\"2027-04-19\",\"2027-04-20\",\"2027-04-21\"],"
    "\"weather_code\":[2,61,80,3,1,0,2,95],"
    "\"temperature_2m_max\":[21,17,16,18,20,22,23,19],\"temperature_2m_min\":[11,10,9,8,9,11,12,13],"
    "\"precipitation_probability_max\":[10,75,60,20,5,0,10,85]}}";

// A mild day with a rainy one after it, by the hour.
static void add_hours(Weather &w, int64_t from)
{
    w.first_hour = from; w.hour_count = kForecastHours;
    for (int i = 0; i < kForecastHours; ++i) {
        const time_t at = from + i * 3600;
        struct tm t; localtime_r(&at, &t);
        const int h = t.tm_hour, day = i < 24 - 12 ? 0 : 1;
        const int warm = h < 5 ? 0 : h < 15 ? h - 5 : std::max(0, 10 - (h - 15));
        const int rain = day ? std::max(0, 75 - 9 * std::abs(h - 13)) : h > 18 ? (h - 18) * 5 : 0;
        w.hours[i] = {static_cast<int8_t>((day ? 10 : 11) + warm * (day ? 7 : 10) / 10),
                      static_cast<uint8_t>(rain > 60 ? 63 : rain > 30 ? 61 : rain > 10 ? 3 : h < 14 ? 2 : 1),
                      static_cast<uint8_t>(rain), h < 6 || h > 20};
    }
}

struct Scene {
    Weather weather = {};
    TimerList timers = {};
    UiState state;
    Scene(Page page, uint8_t theme, uint8_t language, bool dark)
    {
        weather_parse(kNice, kNow, weather);
        add_hours(weather, kNow);
        timers_add(timers, 1, 8, (kNow - 60) * 1000); timers_expire(timers, kNow * 1000);
        timers_add(timers, 2, 10, (kNow + 480) * 1000); timers_add(timers, 4, 30, (kNow + 1500) * 1000);
        timers_add(timers, 5, 60, (kNow + 3300) * 1000);
        state = {page, {theme, language, dark}, kNow * 1000, true, false, false, 25, 82, false, &weather, &timers};
    }
};
static void draw(const Scene &s, const char *name = nullptr)
{
    Gfx g(frame, false, s.state.prefs.dark);
    UiState state = s.state;
    state.weather = &s.weather; state.timers = &s.timers;
    ui_draw(g, state);
    if (name) save(g, name);
}
static const char *const kThemeIds[] = {"modern", "fun", "serious", "futuristic", "ancient", "vintage", "orbit"};

// Sample screens for the README and for checking by eye.
static void test_showcase()
{
    char name[64];
    for (uint8_t th = 0; th < kThemeCount; ++th) {
        for (int dark = 0; dark < 2; ++dark) {
            const char *mode = dark ? "dark" : "light";
            snprintf(name, sizeof(name), "%s_weather_%s", kThemeIds[th], mode); draw(Scene(Page::Weather, th, 0, dark), name);
            snprintf(name, sizeof(name), "%s_timers_%s", kThemeIds[th], mode); draw(Scene(Page::Timers, th, 0, dark), name);
            snprintf(name, sizeof(name), "%s_settings_%s", kThemeIds[th], mode); draw(Scene(Page::Settings, th, 0, dark), name);
        }
    }
    for (uint8_t la = 0; la < kLanguageCount; ++la) for (uint8_t th : {0, 3, 5, 6}) {
        snprintf(name, sizeof(name), "lang_%s_%s_weather", kLanguages[la].code, kThemeIds[th]); draw(Scene(Page::Weather, th, la, false), name);
        snprintf(name, sizeof(name), "lang_%s_%s_timers", kLanguages[la].code, kThemeIds[th]); draw(Scene(Page::Timers, th, la, false), name);
    }
    Scene stale(Page::Weather, kDefaultTheme, 0, true);
    stale.state.now_ms += 86400000; stale.state.update_failed = true;
    draw(stale, "state_stale");
    Scene days(Page::Weather, 0, 0, false); days.weather.hour_count = 0; draw(days, "state_no_hours");
    Scene late(Page::Weather, kDefaultTheme, 0, true); late.state.now_ms += 11 * 3600000LL; draw(late, "state_late");
    for (uint8_t la : {0, 10, 11, 12}) {
        Scene old(Page::Weather, 0, la, false);
        old.state.now_ms += 20 * 86400000LL;
        snprintf(name, sizeof(name), "outdated_%s", kLanguages[la].code); draw(old, name);
    }
    Scene ringing(Page::Timers, kDefaultTheme, 0, true);
    ringing.state.ringing = true; ringing.state.draft_minutes = 0;
    draw(ringing, "state_ringing");
    Gfx g(frame, false, true);
    ui_draw_low_battery(g, {kDefaultTheme, 0, 1}); save(g, "state_low_battery");
}

// Every theme and language with the widest content: nothing missing, nothing cut.
static void test_all_text_fits()
{
    int bad = 0;
    const uint8_t codes[] = {0, 1, 2, 3, 45, 51, 61, 65, 66, 80, 71, 95, 96};
    for (uint8_t th = 0; th < kThemeCount; ++th) for (uint8_t la = 0; la < kLanguageCount; ++la) {
        const auto check = [&](const char *what) {
            if (!g_text_audit.missing && !g_text_audit.overflow) return;
            printf("%s %s %s: %d missing, %d too wide\n", kThemeIds[th], kLanguages[la].code, what, g_text_audit.missing, g_text_audit.overflow);
            g_text_audit = {}; ++bad;
        };
        g_text_audit = {};
        for (int month = 1; month <= 12; ++month) {
            Scene s(Page::Weather, th, la, false);
            const int64_t now = utc_from_civil(2027, month, 16 + month, 21, 28, 0);
            s.state.now_ms = now * 1000; s.state.battery = 100; s.state.external_power = true;
            s.weather.updated = now - (month % 2 ? 0 : 86400);
            s.weather.now_temp = month % 3 ? -28 : -8; s.weather.now_code = codes[month];
            s.state.update_failed = month % 4 == 0;
            for (int i = 0; i < s.weather.count; ++i)
                s.weather.days[i] = {date_add(local_date(now), i), -28, -18, codes[(i + month) % 13], 100};
            s.weather.first_hour = s.weather.updated / 3600 * 3600;
            for (int i = 0; i < kForecastHours; ++i) s.weather.hours[i] = {-28, codes[(i + month) % 13], 100, i % 2 == 0};
            draw(s);
        }
        for (uint8_t code : codes) {                   // every condition beside the longest date
            Scene s(Page::Weather, th, la, false);
            s.weather.updated = utc_from_civil(2027, 12, 28, 21, 28, 0);
            s.weather.now_code = code;
            for (int i = 0; i < s.weather.count; ++i) s.weather.days[i].date = date_add(20271228, i);
            s.state.now_ms = s.weather.updated * 1000;
            draw(s);
        }
        check("weather");
        Scene t(Page::Timers, th, la, false);
        for (int round = 0; round < 3; ++round) {
            t.timers = {};
            for (int i = 0; i < 6; ++i)
                timers_add(t.timers, round == 1 ? kCustomTimer : i, round == 1 ? 1439 - i : 60, kNow * 1000 + (round == 2 ? -60000 : (1439 - i) * 60000LL));
            timers_expire(t.timers, kNow * 1000);
            t.state.draft_minutes = 1439; t.state.ringing = round == 2;
            draw(t);
        }
        check("timers");
        t.timers = {}; draw(t); check("no timers");
        draw(Scene(Page::Settings, th, la, false)); check("settings");
        Scene offline(Page::Weather, th, la, false); offline.weather = {}; draw(offline); check("offline");
        Scene old(Page::Weather, th, la, false); old.state.now_ms += 20 * 86400000LL; draw(old); check("outdated");
        Gfx g(frame, false); ui_draw_low_battery(g, {th, la, 0}); check("low battery");
    }
    TEST_ASSERT_EQUAL(0, bad);
}
static void test_language_tables()
{
    TEST_ASSERT_EQUAL(0, language_index("en")); TEST_ASSERT_EQUAL(1, language_index("it")); TEST_ASSERT_EQUAL(0, language_index("??"));
    for (const Language &l : kLanguages) {
        for (int i = 0; i < static_cast<int>(Text::Count); ++i) TEST_ASSERT_TRUE(l.texts[i] && *l.texts[i]);
        for (const char *s : l.presets) TEST_ASSERT_TRUE(s && *s);
        for (const char *s : l.sky) TEST_ASSERT_TRUE(s && *s);
        for (Text k : {Text::Updated, Text::Ends, Text::Done}) TEST_ASSERT_NOT_NULL(strstr(l[k], "{t}"));
        TEST_ASSERT_NOT_NULL(strstr(l[Text::Min], "{n}")); TEST_ASSERT_NOT_NULL(strstr(l[Text::HoursMin], "{m}"));
    }
}
static void test_capitals_and_templates()
{
    char out[64];
    lang_upper(out, sizeof(out), "Tè größe œufs ñ 25 июня ґї"); TEST_ASSERT_EQUAL_STRING("TÈ GRÖSSE ŒUFS Ñ 25 ИЮНЯ ҐЇ", out);
    lang_upper(out, sizeof(out), "今日 ÷"); TEST_ASSERT_EQUAL_STRING("今日 ÷", out);
    char tiny[8]; lang_upper(tiny, sizeof(tiny), "èèèèèèèè"); TEST_ASSERT_TRUE(strlen(tiny) < 8);
    Marks k; k.d = "25"; k.o = "12月"; k.w = "金";
    lang_expand(out, sizeof(out), kLanguages[language_index("ja")].date, k); TEST_ASSERT_EQUAL_STRING("12月25日(金)", out);
}
// The check used by test_all_text_fits must notice a character no font has.
static void test_missing_character_is_noticed()
{
    static const Glyph glyph[] = {{'a', 0, 0, 0, 0, 0, 5}};
    const Font font = {nullptr, glyph, 1, 10};
    Gfx g(frame, false);
    g_text_audit = {};
    g.text(0, 0, "a☃a", {{&font}});
    TEST_ASSERT_EQUAL(1, g_text_audit.missing);
    g_text_audit = {};
}
static void test_prefs()
{
    TEST_ASSERT_TRUE(prefs_valid(prefs_default()));
    TEST_ASSERT_FALSE(prefs_valid({kThemeCount, 0, 0}));
    TEST_ASSERT_FALSE(prefs_valid({0, kLanguageCount, 0}));
    TEST_ASSERT_FALSE(prefs_valid({0, 0, 255}));
}
// Three days later, an old forecast must be read from the right day.
static void test_old_forecast_uses_right_day()
{
    static uint8_t later[kFrameBytes];
    Scene s(Page::Weather, 0, 0, false);
    s.state.now_ms += 3 * 86400000LL;
    draw(s); memcpy(later, frame, sizeof(later));
    Weather &w = s.weather;
    for (int i = 3; i < w.count; ++i) w.days[i - 3] = w.days[i];
    w.count -= 3;
    draw(s);
    TEST_ASSERT_EQUAL_MEMORY(later, frame, kFrameBytes);
}
static void test_dark_is_exact_negative()
{
    static uint8_t light[kFrameBytes];
    for (uint8_t th = 0; th < kThemeCount; ++th) for (Page page : {Page::Weather, Page::Timers}) {
        draw(Scene(page, th, 0, false)); memcpy(light, frame, sizeof(light));
        draw(Scene(page, th, 0, true));
        for (int i = 0; i < kFrameBytes; ++i) TEST_ASSERT_EQUAL_HEX8(static_cast<uint8_t>(~light[i]), frame[i]);
    }
}
static void test_hits()
{
    Scene sc(Page::Timers, 0, 0, false);
    UiState s = sc.state; s.weather = &sc.weather; s.timers = &sc.timers; s.draft_minutes = 0;
    const auto is = [&](int x, int y, UiAction a, int v = 0) {
        const UiHit h = ui_hit(s, x, y);
        TEST_ASSERT_EQUAL(static_cast<int>(a), static_cast<int>(h.action)); TEST_ASSERT_EQUAL(v, h.value);
    };
    is(100, 770, UiAction::ShowWeather); is(300, 770, UiAction::ShowTimers); is(440, 770, UiAction::ShowSettings);
    is(440, 80, UiAction::CancelTimer); is(440, 350, UiAction::None); is(240, 700, UiAction::None);
    s.draft_minutes = 5; is(240, 700, UiAction::StartDraft); is(400, 560, UiAction::ResetDraft);
    is(400, 490, UiAction::AddPreset, 5); is(400, 630, UiAction::AddMinutes, 30);
    s.prefs.language = language_index("ar");                       // mirrored
    is(40, 80, UiAction::CancelTimer); is(80, 490, UiAction::AddPreset, 5); is(40, 770, UiAction::ShowSettings);
    is(400, 630, UiAction::AddMinutes, 1);
    s.prefs.language = 0; s.page = Page::Settings;
    is(100, 100, UiAction::SetTheme, 0); is(400, 200, UiAction::SetTheme, 5); is(400, 250, UiAction::ToggleDark);
    is(100, 340, UiAction::SetLanguage, 0); is(100, 700, UiAction::SetLanguage, 12); is(400, 700, UiAction::None);
    s.page = Page::Weather; is(240, 700, UiAction::None);
}
static void test_flip_is_half_turn()
{
    Gfx a(frame, false); a.clear(); a.pixel(3, 7, Black);
    Gfx b(frame, true);
    TEST_ASSERT_TRUE(b.is_black(kScreenW - 1 - 3, kScreenH - 1 - 7));
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_timers_sort_and_expire_together); RUN_TEST(test_timers_full_list);
    RUN_TEST(test_timers_cancel_shift_purge); RUN_TEST(test_minutes_left);
    RUN_TEST(test_weather_hours); RUN_TEST(test_timers_reload_and_corruption); RUN_TEST(test_reconcile);
    RUN_TEST(test_daylight_saving_day_change); RUN_TEST(test_dates);
    RUN_TEST(test_weather_good); RUN_TEST(test_weather_bad_keeps_old);
    RUN_TEST(test_language_tables); RUN_TEST(test_capitals_and_templates); RUN_TEST(test_prefs);
    RUN_TEST(test_missing_character_is_noticed);
    RUN_TEST(test_all_text_fits); RUN_TEST(test_old_forecast_uses_right_day); RUN_TEST(test_dark_is_exact_negative); RUN_TEST(test_showcase);
    RUN_TEST(test_hits); RUN_TEST(test_flip_is_half_turn);
    return UNITY_END();
}
