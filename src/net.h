#pragma once
#include <cstdint>
#include "weather.h"

struct NetCache { uint8_t bssid[6]; uint8_t channel; };   // channel 0 = unknown

struct NetResult {
    bool weather_ok;
    bool time_ok;
    int64_t clock_shift_ms;    // how far the time sync moved the clock
};
// Turns Wi-Fi on, updates weather (and the clock, if asked), turns Wi-Fi off.
NetResult net_update(Weather &weather, NetCache &cache, bool sync_time);
