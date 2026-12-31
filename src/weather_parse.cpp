#include "weather.h"
#include <cmath>
#include <cstdio>
#include "cJSON.h"
#include "clock_logic.h"

static bool in_range(const cJSON *v, double lo, double hi)
{
    return cJSON_IsNumber(v) && v->valuedouble >= lo && v->valuedouble <= hi;
}

static int8_t rounded(const cJSON *v) { return static_cast<int8_t>(std::lround(v->valuedouble)); }

static uint8_t rain_or_unknown(const cJSON *v)
{
    return in_range(v, 0, 100) ? static_cast<uint8_t>(std::lround(v->valuedouble)) : kRainUnknown;
}

static bool is_night(const cJSON *is_day) { return cJSON_IsNumber(is_day) && is_day->valuedouble == 0; }

// Follows the lists node by node: looking items up by number is slow in cJSON.
static void parse_hours(const cJSON *root, Weather &w)
{
    const cJSON *hourly = cJSON_GetObjectItem(root, "hourly");
    const cJSON *offset = cJSON_GetObjectItem(root, "utc_offset_seconds");
    const auto first = [&](const char *name) {
        const cJSON *list = cJSON_GetObjectItem(hourly, name);
        return list ? list->child : nullptr;
    };
    const cJSON *time = first("time"), *temp = first("temperature_2m"), *code = first("weather_code");
    const cJSON *rain = first("precipitation_probability"), *day = first("is_day");
    int y, m, d, h, min;
    if (!cJSON_IsString(time) || sscanf(time->valuestring, "%4d-%2d-%2dT%2d:%2d", &y, &m, &d, &h, &min) != 5 ||
        !in_range(offset, -86400, 86400)) return;
    // The reply uses one offset throughout, even when the clocks change on the way.
    w.first_hour = utc_from_civil(y, m, d, h, min, 0) - static_cast<int64_t>(offset->valuedouble);
    while (w.hour_count < kForecastHours && in_range(temp, -90, 70) && in_range(code, 0, 99)) {
        w.hours[w.hour_count++] = {rounded(temp), static_cast<uint8_t>(code->valuedouble), rain_or_unknown(rain), is_night(day)};
        temp = temp->next;
        code = code->next;
        if (rain) rain = rain->next;
        if (day) day = day->next;
    }
}

static bool parse_root(const cJSON *root, int64_t now, Weather &out)
{
    const cJSON *current = cJSON_GetObjectItem(root, "current");
    const cJSON *daily = cJSON_GetObjectItem(root, "daily");
    const cJSON *temp = cJSON_GetObjectItem(current, "temperature_2m");
    const cJSON *code = cJSON_GetObjectItem(current, "weather_code");
    if (!in_range(temp, -90, 70) || !in_range(code, 0, 99)) return false;

    Weather w = {};
    w.updated = now;
    w.now_temp = rounded(temp);
    w.now_code = static_cast<uint8_t>(code->valuedouble);
    w.now_night = is_night(cJSON_GetObjectItem(current, "is_day"));

    const cJSON *time = cJSON_GetObjectItem(daily, "time");
    const cJSON *codes = cJSON_GetObjectItem(daily, "weather_code");
    const cJSON *highs = cJSON_GetObjectItem(daily, "temperature_2m_max");
    const cJSON *lows = cJSON_GetObjectItem(daily, "temperature_2m_min");
    const cJSON *rain = cJSON_GetObjectItem(daily, "precipitation_probability_max");
    const int n = cJSON_GetArraySize(time);
    for (int i = 0; i < n && w.count < kForecastDays; ++i) {
        const cJSON *date = cJSON_GetArrayItem(time, i);
        const cJSON *c = cJSON_GetArrayItem(codes, i);
        const cJSON *hi = cJSON_GetArrayItem(highs, i);
        const cJSON *lo = cJSON_GetArrayItem(lows, i);
        const cJSON *r = cJSON_GetArrayItem(rain, i);
        int y, m, d;
        // The far end of the forecast can hold nulls: stop there.
        if (!cJSON_IsString(date) || sscanf(date->valuestring, "%4d-%2d-%2d", &y, &m, &d) != 3 ||
            !in_range(c, 0, 99) || !in_range(hi, -90, 70) || !in_range(lo, -90, 70)) break;
        WeatherDay &day = w.days[w.count++];
        day.date = y * 10000 + m * 100 + d;
        day.tmax = rounded(hi);
        day.tmin = rounded(lo);
        day.code = static_cast<uint8_t>(c->valuedouble);
        day.rain = rain_or_unknown(r);
    }
    if (w.count < 2) return false;
    parse_hours(root, w);
    out = w;
    return true;
}

bool weather_parse(const char *json, int64_t now, Weather &out)
{
    cJSON *root = cJSON_Parse(json);
    const bool ok = root && parse_root(root, now, out);
    cJSON_Delete(root);
    return ok;
}

Sky weather_sky(uint8_t c)
{
    switch (c) {
    case 0: return Sky::Clear;
    case 1: return Sky::MostlyClear;
    case 2: return Sky::Partly;
    case 45: case 48: return Sky::Fog;
    case 56: case 57: case 66: case 67: return Sky::Freezing;
    case 65: case 82: return Sky::HeavyRain;
    case 80: case 81: return Sky::Showers;
    case 85: case 86: return Sky::Snow;
    case 96: case 99: return Sky::Hail;
    }
    if (c >= 51 && c <= 55) return Sky::Drizzle;
    if (c >= 61 && c <= 63) return Sky::Rain;
    if (c >= 71 && c <= 77) return Sky::Snow;
    if (c >= 95) return Sky::Storm;
    return Sky::Overcast;
}
