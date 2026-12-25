#include <unity.h>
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

static constexpr size_t kSlots = sizeof(kWeatherSlots) / sizeof(kWeatherSlots[0]);
static int64_t slot(int64_t t) { return next_weather_slot(t, kWeatherSlots, kSlots); }

// --- timers ---
static void test_timers_sort_and_expire_together()
{
    TimerList l = {};
    TEST_ASSERT_EQUAL(-1, timers_next_end(l));
    timers_add(l, "c", 3000); timers_add(l, "a", 1000); timers_add(l, "b", 1000);
    TEST_ASSERT_EQUAL(1000, timers_next_end(l));
    TEST_ASSERT_EQUAL(0, timers_expire(l, 999));
    TEST_ASSERT_EQUAL(2, timers_expire(l, 1000));
    TEST_ASSERT_EQUAL(0, timers_expire(l, 1000));      // rings once
    TEST_ASSERT_EQUAL(1, timers_running(l));
    TEST_ASSERT_EQUAL_STRING("c", l.items[0].name);
}
static void test_timers_full_list()
{
    TimerList l = {};
    for (int i = 0; i < kMaxTimers; ++i) TEST_ASSERT_TRUE(timers_add(l, "t", 1000 * (i + 1)));
    TEST_ASSERT_FALSE(timers_add(l, "x", 1));
    timers_expire(l, 2000);
    TEST_ASSERT_TRUE(timers_add(l, "x", 9000));        // replaces the oldest expired
    int expired_end = 0;
    for (auto &t : l.items) if (t.state == TimerState::Expired) expired_end = t.end_ms;
    TEST_ASSERT_EQUAL(2000, expired_end);
}
static void test_timers_cancel_shift_purge()
{
    TimerList l = {};
    timers_add(l, "a", 1000); timers_add(l, "b", 2000);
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
    Timer t = {600000, TimerState::Running, ""};
    TEST_ASSERT_EQUAL(10, timer_minutes_left(t, 0));
    TEST_ASSERT_EQUAL(10, timer_minutes_left(t, 1));
    TEST_ASSERT_EQUAL(1, timer_minutes_left(t, 599999));
    TEST_ASSERT_EQUAL(0, timer_minutes_left(t, 700000));
}
static void test_timers_reload_and_corruption()
{
    TimerList l = {};
    timers_add(l, "Tè", 5000);
    TimerList copy; memcpy(&copy, &l, sizeof(l));      // what flash storage does
    timers_sanitize(copy);
    TEST_ASSERT_EQUAL(1, timers_expire(copy, 9000));   // ended while the device was off
    memset(&copy, 0xFF, sizeof(copy));
    timers_sanitize(copy);
    TEST_ASSERT_EQUAL(0, timers_running(copy));
    timers_add(l, "1234567890123è", 1);                // cut must not split the è
    for (auto &t : l.items) if (t.end_ms == 1) TEST_ASSERT_EQUAL_STRING("1234567890123", t.name);
}

// --- clock ---
static void test_reconcile()
{
    TEST_ASSERT_EQUAL(5000, clock_reconcile_ms(4200, 5));
    TEST_ASSERT_EQUAL(5400, clock_reconcile_ms(5400, 5));
    TEST_ASSERT_EQUAL(5999, clock_reconcile_ms(6300, 5));
}
static void test_slots_and_dst()
{
    const int64_t d25 = utc_from_civil(2026, 12, 25, 0, 0, 0);     // 01:00 local
    TEST_ASSERT_EQUAL(d25 + 5 * 3600, slot(d25));                  // 06:00
    TEST_ASSERT_EQUAL(d25 + 8 * 3600, slot(d25 + 5 * 3600));       // strictly after
    TEST_ASSERT_EQUAL(d25 + 23 * 3600 + 300, slot(d25 + 21 * 3600)); // 00:05 next day
    // Clocks go forward on 28 March 2027: 06:00 is 04:00 UTC instead of 05:00.
    TEST_ASSERT_EQUAL(utc_from_civil(2027, 3, 28, 4, 0, 0), slot(utc_from_civil(2027, 3, 28, 0, 0, 0)));
    TEST_ASSERT_EQUAL(utc_from_civil(2027, 10, 31, 5, 0, 0), slot(utc_from_civil(2027, 10, 31, 0, 0, 0)));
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
static void test_screens()
{
    Gfx g(frame, false);
    Weather w = {};
    const int64_t now = utc_from_civil(2026, 12, 25, 13, 5, 0);
    weather_parse(kReply, now, w);
    TimerList l = {}, none = {};
    UiState s = {Page::Weather, now * 1000, true, false, false, 0, 82, false, &w, &none};
    ui_draw(g, s); save(g, "meteo");
    s.update_failed = true; s.battery = 100; s.external_power = true; s.now_ms += 86400000; w.now_temp = -12; w.now_code = 66;
    ui_draw(g, s); save(g, "meteo_vecchio");
    Weather empty = {}; s.weather = &empty; ui_draw(g, s); save(g, "meteo_assente");
    s = {Page::Timers, now * 1000, true, false, false, 0, 82, false, &w, &none};
    ui_draw(g, s); save(g, "timer_vuoto");
    timers_add(l, "Pasta", (now - 60) * 1000); timers_expire(l, now * 1000);
    timers_add(l, "Bucato", (now + 3600) * 1000); timers_add(l, "Tè", (now + 200) * 1000);
    timers_add(l, "1h 25m", (now + 5100) * 1000); timers_add(l, "23h 59m", (now + 86340) * 1000);
    timers_add(l, "Forno", (now + 1700) * 1000);
    s.timers = &l; s.draft_minutes = 85; s.battery = 7;
    ui_draw(g, s); save(g, "timer_pieno");
    s.ringing = true; s.draft_minutes = 0; ui_draw(g, s); save(g, "timer_suona");
    ui_draw_low_battery(g); save(g, "batteria");
}
static void test_inverted_is_exact_negative()
{
    static uint8_t other[kFrameBytes];
    Weather w = {};
    const int64_t now = utc_from_civil(2026, 12, 25, 13, 5, 0);
    weather_parse(kReply, now, w);
    TimerList l = {};
    timers_add(l, "Pasta", (now - 60) * 1000); timers_expire(l, now * 1000);
    timers_add(l, "Forno", (now + 1700) * 1000);
    Gfx normal(frame, false), inverted(other, false, true);
    for (Page page : {Page::Weather, Page::Timers}) {
        const UiState s = {page, now * 1000, true, false, false, 25, 82, false, &w, &l};
        ui_draw(normal, s); ui_draw(inverted, s);
        for (int i = 0; i < kFrameBytes; ++i) TEST_ASSERT_EQUAL_HEX8(static_cast<uint8_t>(~frame[i]), other[i]);
        save(inverted, page == Page::Weather ? "scuro_meteo" : "scuro_timer");
    }
}
// Sample screens used by the README.
static void test_showcase()
{
    const char *reply =
        "{\"current\":{\"temperature_2m\":18.2,\"weather_code\":2},\"daily\":{"
        "\"time\":[\"2027-04-14\",\"2027-04-15\",\"2027-04-16\",\"2027-04-17\",\"2027-04-18\",\"2027-04-19\",\"2027-04-20\",\"2027-04-21\"],"
        "\"weather_code\":[2,61,80,3,1,0,2,95],"
        "\"temperature_2m_max\":[21,17,16,18,20,22,23,19],\"temperature_2m_min\":[11,10,9,8,9,11,12,13],"
        "\"precipitation_probability_max\":[10,75,60,20,5,0,10,85]}}";
    const int64_t now = utc_from_civil(2027, 4, 14, 10, 0, 0);
    Weather w = {};
    TEST_ASSERT_TRUE(weather_parse(reply, now, w));
    TimerList l = {};
    timers_add(l, "Uova", (now - 60) * 1000); timers_expire(l, now * 1000);
    timers_add(l, "Pasta", (now + 480) * 1000); timers_add(l, "Forno", (now + 1500) * 1000);
    timers_add(l, "Bucato", (now + 3300) * 1000);
    for (bool dark : {false, true}) {
        Gfx g(frame, false, dark);
        for (Page page : {Page::Weather, Page::Timers}) {
            const UiState s = {page, now * 1000, true, false, false, 25, 82, false, &w, &l};
            ui_draw(g, s);
            save(g, page == Page::Weather ? dark ? "readme_weather_dark" : "readme_weather_light"
                                          : dark ? "readme_timers_dark" : "readme_timers_light");
        }
    }
}
static void test_hits()
{
    TimerList l = {}; Weather w = {};
    UiState s = {Page::Timers, 0, true, false, false, 0, 50, false, &w, &l};
    TEST_ASSERT_TRUE(ui_hit(s, 100, 770).action == UiAction::ShowWeather);
    TEST_ASSERT_TRUE(ui_hit(s, 400, 770).action == UiAction::ShowTimers);
    TEST_ASSERT_TRUE(ui_hit(s, 440, 80).action == UiAction::None);     // no timer in that row
    TEST_ASSERT_TRUE(ui_hit(s, 240, 700).action == UiAction::None);    // nothing to start
    timers_add(l, "a", 1); s.draft_minutes = 5;
    TEST_ASSERT_TRUE(ui_hit(s, 440, 80).action == UiAction::CancelTimer);
    TEST_ASSERT_TRUE(ui_hit(s, 240, 700).action == UiAction::StartDraft);
    const UiHit p = ui_hit(s, 400, 490);
    TEST_ASSERT_TRUE(p.action == UiAction::AddPreset); TEST_ASSERT_EQUAL(5, p.value);
    TEST_ASSERT_EQUAL(30, ui_hit(s, 400, 630).value);
    s.page = Page::Weather;
    TEST_ASSERT_TRUE(ui_hit(s, 240, 700).action == UiAction::None);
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
    RUN_TEST(test_timers_reload_and_corruption); RUN_TEST(test_reconcile);
    RUN_TEST(test_slots_and_dst); RUN_TEST(test_dates);
    RUN_TEST(test_weather_good); RUN_TEST(test_weather_bad_keeps_old);
    RUN_TEST(test_screens); RUN_TEST(test_inverted_is_exact_negative); RUN_TEST(test_showcase); RUN_TEST(test_hits); RUN_TEST(test_flip_is_half_turn);
    return UNITY_END();
}
