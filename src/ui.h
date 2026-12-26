#pragma once
#include <cstddef>
#include "gfx.h"
#include "lang.h"
#include "themes.h"
#include "timers.h"
#include "weather.h"

enum class Page : uint8_t { Weather, Timers, Settings };

// Saved in flash.
struct Prefs { uint8_t theme, language, dark; };
Prefs prefs_default();
bool prefs_valid(const Prefs &p);

struct UiState {
    Page page;
    Prefs prefs;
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

enum class UiAction : uint8_t {
    None, ShowWeather, ShowTimers, ShowSettings, CancelTimer, AddPreset, AddMinutes, ResetDraft, StartDraft,
    SetTheme, SetLanguage, ToggleDark
};
struct UiHit { UiAction action; int value; };

constexpr int kMaxDraftMinutes = 23 * 60 + 59;

// Draw in the ink order of `g`: call g.set_invert(prefs.dark) first.
void ui_draw(Gfx &g, const UiState &s);
void ui_draw_low_battery(Gfx &g, const Prefs &prefs);
// What a tap at a portrait position means on the page being shown.
UiHit ui_hit(const UiState &s, int x, int y);
