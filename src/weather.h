#pragma once
#include <cstdint>

constexpr int kForecastDays = 10;       // two spare days, in case updates fail
constexpr int kForecastHours = 72;      // enough for today and tomorrow, also a day later
constexpr uint8_t kRainUnknown = 255;

struct WeatherDay {
    int32_t date;        // yyyymmdd, local
    int8_t tmin, tmax;
    uint8_t code;        // WMO weather code
    uint8_t rain;        // percent, or kRainUnknown
};

struct WeatherHour {
    int8_t temp;
    uint8_t code, rain;  // as in WeatherDay
    bool night;
};

// Plain data: kept in RTC memory through deep sleep.
struct Weather {
    int64_t updated;     // UTC seconds, 0 = never
    int8_t now_temp;
    uint8_t now_code;
    bool now_night;
    uint8_t count;
    uint8_t hour_count;  // can be 0: the days alone are still useful
    int64_t first_hour;  // UTC seconds of hours[0]; the others follow without gaps
    WeatherDay days[kForecastDays];
    WeatherHour hours[kForecastHours];
};

// Parses an Open-Meteo reply. On failure `out` is unchanged.
bool weather_parse(const char *json, int64_t now, Weather &out);

// Same order as SKY in tools/languages.py.
enum class Sky : uint8_t { Clear, MostlyClear, Partly, Overcast, Fog, Drizzle, Rain, HeavyRain, Freezing, Showers, Snow, Storm, Hail };
constexpr int kSkyCount = 13;
Sky weather_sky(uint8_t code);
