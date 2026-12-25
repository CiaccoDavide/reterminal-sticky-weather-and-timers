#pragma once
#include <cstddef>
#include "gfx.h"
#include "timers.h"
#include "weather.h"

enum class Page : uint8_t { Weather, Timers };

struct UiState {
    Page page;
    int64_t now_ms;            // UTC
    bool clock_valid;          // false until the first network time sync
    bool update_failed;        // last weather update did not work
    bool ringing;
    int draft_minutes;         // duration being composed
    int battery;               // percent, -1 = unknown
    bool external_power;
    const Weather *weather;
    const TimerList *timers;
};

enum class UiAction : uint8_t { None, ShowWeather, ShowTimers, CancelTimer, AddPreset, AddMinutes, ResetDraft, StartDraft };
struct UiHit { UiAction action; int value; };

constexpr int kMaxDraftMinutes = 23 * 60 + 59;

// "8 min", "1 h" or "1h 25m".
void ui_duration(char *out, size_t size, int minutes);
void ui_draw(Gfx &g, const UiState &s);
void ui_draw_low_battery(Gfx &g);
// What a tap at a portrait position means on the page being shown.
UiHit ui_hit(const UiState &s, int x, int y);
