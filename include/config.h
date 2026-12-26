#pragma once
#include <cstdint>

// --- Timers -----------------------------------------------------------------
struct Preset { const char *name; uint16_t minutes; };
// Exactly six. An empty name uses the built-in translated one for that place:
// Tea, Eggs, Pasta, Rice, Oven, Laundry. Any other name is shown as written; keep it
// to about 9 letters. For Japanese or Chinese names, run tools/make_fonts.py afterwards.
constexpr Preset kPresets[6] = {
    {"", 4}, {"", 8}, {"", 10},
    {"", 15}, {"", 30}, {"", 60},
};
constexpr uint32_t kAlarmSeconds = 120;     // how long an alarm keeps sounding
constexpr uint32_t kAlarmToneAHz = 2400;
constexpr uint32_t kAlarmToneBHz = 3200;

// --- Weather ----------------------------------------------------------------
// The forecast is downloaded only when OK is pressed, and once after a reset.
constexpr char kTimezone[] = "CET-1CEST,M3.5.0,M10.5.0/3";
constexpr uint32_t kWifiTimeoutMs = 10000;
constexpr uint32_t kNtpEverySeconds = 24 * 3600;

// --- Power ------------------------------------------------------------------
constexpr uint32_t kIdleWeatherMs = 10000;  // awake time after the last input, weather page
constexpr uint32_t kIdleMs = 30000;         // the same on the other pages
constexpr int kLowBatteryPercent = 5;

// --- Look -------------------------------------------------------------------
// Used until something is chosen on the device's settings page.
// Themes: 0 modern, 1 fun, 2 serious, 3 futuristic, 4 ancient, 5 vintage, 6 orbit
constexpr uint8_t kDefaultTheme = 3;
// "en" "it" "es" "fr" "de" "nl" "pt" "pt-BR" "ru" "uk" "ja" "zh-Hans" "ar"
constexpr char kDefaultLanguage[] = "en";
constexpr bool kInvertColors = true;        // true = dark, white on black
constexpr bool kFlipScreen = false;         // true turns picture and touch by 180 degrees
