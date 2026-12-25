#pragma once
#include <cstdint>

// --- Timers -----------------------------------------------------------------
struct Preset { const char *name; uint16_t minutes; };
// Exactly six, shown as two rows of three. Names: up to 9 characters.
constexpr Preset kPresets[6] = {
    {"Tè", 4}, {"Uova", 8}, {"Pasta", 10},
    {"Riso", 15}, {"Forno", 30}, {"Bucato", 60},
};
constexpr uint32_t kAlarmSeconds = 120;     // how long an alarm keeps sounding
constexpr uint32_t kAlarmToneAHz = 2400;
constexpr uint32_t kAlarmToneBHz = 3200;

// --- Weather ----------------------------------------------------------------
// Local times of the automatic updates, as minutes after midnight, ascending.
constexpr uint16_t kWeatherSlots[] = {5, 360, 540, 720, 900, 1080, 1260};
constexpr char kTimezone[] = "CET-1CEST,M3.5.0,M10.5.0/3";
constexpr uint32_t kWifiTimeoutMs = 10000;
constexpr uint32_t kNtpEverySeconds = 24 * 3600;

// --- Power ------------------------------------------------------------------
constexpr uint32_t kIdleMs = 30000;         // awake time after the last input
constexpr int kLowBatteryPercent = 5;

// --- Display ----------------------------------------------------------------
constexpr bool kInvertColors = true;       // true = white on black
constexpr bool kFlipScreen = false;         // true turns picture and touch by 180 degrees
