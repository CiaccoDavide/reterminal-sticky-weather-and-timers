#include <algorithm>
#include <cstring>
#include "board.h"
#include "buzzer.h"
#include "clock.h"
#include "clock_logic.h"
#include "config.h"
#include "display.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "input.h"
#include "net.h"
#include "sticky_sht40.h"
#include "storage.h"
#include "timers.h"
#include "ui.h"

namespace {

constexpr char kTag[] = "app";
constexpr uint32_t kMagic = 0x53544B36;
constexpr int64_t kExpiredKeepMs = 3600 * 1000;

// Survives deep sleep in RTC memory. Also saved in flash, for when the power is cut.
struct Retained {
    uint32_t magic;
    Weather weather;
    NetCache net;
    int64_t last_sync;        // UTC seconds of the last clock sync
    int32_t drawn_date;       // local date on the screen
    Usage usage;              // for the battery log
    Page page;                // page left on the screen
    bool update_failed;
    bool low_battery_shown;
};
RTC_DATA_ATTR Retained r;

TimerList timers;
Prefs prefs;
Battery battery;
int draft = 0;
bool display_ready = false;
int64_t light_us = 0;          // light sleep since the start
bool clean_redraw = false;     // the next drawing changes everything: use a full refresh

int32_t today() { return clock_valid() ? local_date(clock_ms() / 1000) : 0; }

void log_battery()
{
    if (clock_valid() && storage_log_battery(clock_ms() / 1000, battery, board_external_power(), r.usage))
        r.usage = {};
}

void ensure_display()
{
    if (display_ready) return;
    ESP_ERROR_CHECK(display_init());
    display_ready = true;
}

void draw(bool full = false)
{
    ensure_display();
    display_gfx().set_invert(prefs.dark);
    const UiState s = {r.page, prefs, clock_ms(), clock_valid(), r.update_failed, buzzer_ringing(), draft,
                       battery.percent, board_external_power(), &r.weather, &timers};
    ui_draw(display_gfx(), s);
    full |= clean_redraw;
    clean_redraw = false;
    if ((full ? display_full() : display_partial()) != ESP_OK) display_full();
    r.low_battery_shown = false;
    r.drawn_date = today();
}

void timers_changed()
{
    storage_save_timers(timers);
    const int64_t end = timers_next_end(timers);
    buzzer_schedule_alarm(end < 0 ? -1 : std::max<int64_t>(0, end - clock_ms()));
}

// Marks due timers; true if any has just ended (the sound is then on).
bool check_expired()
{
    if (!timers_expire(timers, clock_ms())) return false;
    ESP_LOGI(kTag, "Timer ended");
    buzzer_start_alarm();
    timers_changed();
    r.page = Page::Timers;
    return true;
}

void update_weather()
{
    const int64_t now = clock_ms() / 1000;
    const bool sync = !clock_valid() || now - r.last_sync > kNtpEverySeconds || now < r.last_sync;
    const NetResult net = net_update(r.weather, r.net, sync);
    if (net.clock_shift_ms) {
        timers_shift(timers, net.clock_shift_ms);      // durations stay the same
        timers_changed();
    }
    if (net.time_ok) r.last_sync = clock_ms() / 1000;
    r.update_failed = !net.weather_ok;
    battery = board_battery();
    log_battery();
    storage_save_state(&r, sizeof(r));
}

void load_state()
{
    if (storage_load_state(&r, sizeof(r)) && r.magic == kMagic && r.weather.count <= kForecastDays &&
        r.weather.hour_count <= kForecastHours) return;
    r = Retained{};
    r.magic = kMagic;
}

// Until a button is pressed: nothing is scheduled.
[[noreturn]] void switch_off()
{
    if (display_ready) display_sleep();
    r.usage.light_sleep_ms += static_cast<uint32_t>(light_us / 1000);
    r.usage.awake_ms += static_cast<uint32_t>((esp_timer_get_time() - light_us) / 1000);
    storage_save_state(&r, sizeof(r));
    board_off();
}

void add_timer(int8_t preset, int minutes)
{
    // Whole new minutes start at the tap, so the count begins at the full value.
    if (!timers_add(timers, preset, static_cast<uint16_t>(minutes), clock_ms() + minutes * 60000LL)) return;    // all six running
    timers_changed();
}

void start_draft()
{
    if (!draft) return;
    add_timer(kCustomTimer, draft);
    draft = 0;
}

void show_page(Page page) { if (r.page != page) { r.page = page; draft = 0; } }

void set_prefs(const Prefs &p)
{
    if (!memcmp(&p, &prefs, sizeof(p))) return;
    prefs = p;
    storage_save_prefs(prefs);
    clean_redraw = true;
}

void handle(const InputEvent &e)
{
    const UiState s = {r.page, prefs, clock_ms(), clock_valid(), false, false, draft, -1, false, &r.weather, &timers};
    buzzer_click();
    switch (e.key) {
    case Key::Up: show_page(Page::Weather); return;
    case Key::Down: show_page(Page::Timers); return;
    case Key::Ok:
        if (r.page == Page::Weather) update_weather();
        else if (r.page == Page::Timers) start_draft();
        else show_page(Page::Weather);
        return;
    case Key::Tap: break;
    }
    const UiHit hit = ui_hit(s, e.x, e.y);
    switch (hit.action) {
    case UiAction::None: return;
    case UiAction::ShowWeather: show_page(Page::Weather); return;
    case UiAction::ShowTimers: show_page(Page::Timers); return;
    case UiAction::ShowSettings: show_page(Page::Settings); return;
    case UiAction::SetTheme: { Prefs p = prefs; p.theme = static_cast<uint8_t>(hit.value); set_prefs(p); return; }
    case UiAction::SetLanguage: { Prefs p = prefs; p.language = static_cast<uint8_t>(hit.value); set_prefs(p); return; }
    case UiAction::ToggleDark: { Prefs p = prefs; p.dark = !p.dark; set_prefs(p); return; }
    case UiAction::CancelTimer: timers_remove(timers, hit.value); timers_changed(); return;
    case UiAction::AddPreset: add_timer(static_cast<int8_t>(hit.value), kPresets[hit.value].minutes); return;
    case UiAction::AddMinutes: draft = std::min(draft + hit.value, kMaxDraftMinutes); return;
    case UiAction::ResetDraft: draft = 0; return;
    case UiAction::StartDraft: start_draft(); return;
    }
}

// Awake and responsive, until nothing has happened for a while.
void interact()
{
    input_touch(true);
    const auto idle_end = [] {
        return esp_timer_get_time() + (r.page == Page::Weather ? kIdleWeatherMs : kIdleMs) * 1000LL;
    };
    int64_t idle_at = idle_end();
    bool was_ringing = buzzer_ringing();
    while (true) {
        InputEvent e;
        bool redraw = false, active = false;
        if (input_wait(e, 50)) {
            do {                                       // take quick taps together
                if (buzzer_ringing()) buzzer_stop_alarm(); else handle(e);
            } while (input_wait(e, 0));
            redraw = active = true;
        }
        if (check_expired()) redraw = active = true;
        const bool ringing = buzzer_ringing();
        if (ringing != was_ringing) { was_ringing = ringing; redraw = true; }
        if (redraw) draw();
        if (active) idle_at = idle_end();              // counted from the finished picture
        if (ringing) idle_at = std::max(idle_at, esp_timer_get_time() + 5000000LL);
        if (esp_timer_get_time() >= idle_at) break;
    }
    input_touch(false);
    // Leave neither a half-set timer nor the settings on the sleeping screen.
    const bool settings = r.page == Page::Settings;
    if (settings) r.page = Page::Weather;
    if (draft || settings) { draft = 0; if (!settings || !timers_running(timers)) draw(settings); }
}

// Light sleep with a refresh each minute. Returns when someone is needed.
void sleep_with_timers()
{
    if (r.page != Page::Timers) { r.page = Page::Timers; draw(); }
    while (timers_running(timers)) {
        display_standby();
        const int64_t now = clock_ms();
        const int64_t end = timers_next_end(timers);
        // Skip a minute update that would still be drawing at the deadline.
        int64_t until = (now / 60000 + 1) * 60000;
        if (until > end - 4000) until = end;
        const int64_t asleep_at = esp_timer_get_time();
        const WakeCause cause = board_light_sleep(until - now);
        light_us += esp_timer_get_time() - asleep_at;
        clock_resync();
        const int64_t left = timers_next_end(timers) - clock_ms();
        buzzer_schedule_alarm(std::max<int64_t>(left, 0));
        if (cause != WakeCause::Timer) {
            input_ignore_held();
            buzzer_click();
            if (cause == WakeCause::Up) r.page = Page::Weather;
            if (check_expired() || cause == WakeCause::Up) draw();
            return;
        }
        if (check_expired()) { draw(); return; }
        if (until != end) {
            battery = board_battery();
            draw();
            if (check_expired()) { draw(); return; }
        }
    }
}

}  // namespace

extern "C" void app_main()
{
    const WakeCause cause = board_wake_cause();
    ESP_ERROR_CHECK(board_init());
    buzzer_init();
    if (cause == WakeCause::Reset) buzzer_click();      // the button can be let go
    storage_init();
    sticky_sht40_init(board_sensor_bus());
    clock_init();
    if (cause == WakeCause::Reset || r.magic != kMagic) {
        load_state();
        storage_print_battery_log();
        ESP_LOGI(kTag, "Saved forecast: %d days, %d hours", r.weather.count, r.weather.hour_count);
    }
    storage_load_timers(timers);
    prefs = storage_load_prefs();
    if (!clock_valid() && timers_running(timers)) timers = TimerList{};   // end times are meaningless
    if (timers_purge(timers, clock_ms(), kExpiredKeepMs)) storage_save_timers(timers);
    battery = board_battery();
    ESP_LOGI(kTag, "Wake %d, battery %d%%, %.1f mAh, %d mV", static_cast<int>(cause), battery.percent,
             battery.remaining_raw / 10.0, battery.voltage_mv);

    if (battery.percent >= 0 && battery.percent <= kLowBatteryPercent && !board_external_power() &&
        !timers_running(timers)) {
        if (!r.low_battery_shown) {
            ensure_display();
            display_gfx().set_invert(prefs.dark);
            ui_draw_low_battery(display_gfx(), prefs);
            display_full();
            r.low_battery_shown = true;
        }
        switch_off();
    }

    // Only happens after going to sleep with stuck buttons: see board_off.
    if (cause == WakeCause::Timer && !timers_running(timers)) switch_off();
    if (cause != WakeCause::Reset) log_battery();

    if (timers_running(timers)) timers_changed();      // re-arm after a reset

    input_init();
    if (cause == WakeCause::Reset) {
        r.page = timers_running(timers) ? Page::Timers : Page::Weather;
        update_weather();
        check_expired();
        draw(true);
    } else {
        buzzer_click();
        const Page before = r.page;
        if (cause == WakeCause::Up) r.page = Page::Weather;
        if (cause == WakeCause::Down) r.page = Page::Timers;
        const bool update = cause == WakeCause::Ok && r.page == Page::Weather;
        input_touch(true);
        if (update) update_weather();
        // Leave the screen alone when it already shows the right thing.
        if (update || r.page != before || r.drawn_date != today() || r.low_battery_shown || r.page == Page::Timers) draw(true);
    }

    while (true) {
        interact();
        if (!timers_running(timers)) switch_off();
        sleep_with_timers();
    }
}
