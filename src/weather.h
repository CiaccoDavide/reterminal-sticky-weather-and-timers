#pragma once
#include <cstdint>

constexpr int kForecastDays = 10;       // two spare days, in case updates fail
constexpr uint8_t kRainUnknown = 255;

struct WeatherDay {
    int32_t date;        // yyyymmdd, local
    int8_t tmin, tmax;
    uint8_t code;        // WMO weather code
    uint8_t rain;        // percent, or kRainUnknown
};

// Plain data: kept in RTC memory through deep sleep.
struct Weather {
    int64_t updated;     // UTC seconds, 0 = never
    int8_t now_temp;
    uint8_t now_code;
    uint8_t count;
    WeatherDay days[kForecastDays];
};

// Parses an Open-Meteo reply. On failure `out` is unchanged.
bool weather_parse(const char *json, int64_t now, Weather &out);

enum class Sky : uint8_t { Clear, Partly, Cloudy, Fog, Drizzle, Rain, Snow, Storm };
Sky weather_sky(uint8_t code);
const char *weather_text(uint8_t code);   // Italian
