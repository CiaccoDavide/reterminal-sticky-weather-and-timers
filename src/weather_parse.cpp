#include "weather.h"
#include <cmath>
#include <cstdio>
#include "cJSON.h"

static bool in_range(const cJSON *v, double lo, double hi)
{
    return cJSON_IsNumber(v) && v->valuedouble >= lo && v->valuedouble <= hi;
}

static int8_t rounded(const cJSON *v) { return static_cast<int8_t>(std::lround(v->valuedouble)); }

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
        day.rain = in_range(r, 0, 100) ? static_cast<uint8_t>(std::lround(r->valuedouble)) : kRainUnknown;
    }
    if (w.count < 2) return false;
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
    if (c <= 1) return Sky::Clear;
    if (c == 2) return Sky::Partly;
    if (c == 3) return Sky::Cloudy;
    if (c == 45 || c == 48) return Sky::Fog;
    if (c >= 51 && c <= 57) return Sky::Drizzle;
    if ((c >= 71 && c <= 77) || c == 85 || c == 86) return Sky::Snow;
    if (c >= 95) return Sky::Storm;
    if (c >= 61 && c <= 82) return Sky::Rain;
    return Sky::Cloudy;
}

const char *weather_text(uint8_t c)
{
    switch (c) {
    case 0: return "Sereno";
    case 1: return "Quasi sereno";
    case 2: return "Poco nuvoloso";
    case 3: return "Coperto";
    case 45: case 48: return "Nebbia";
    case 56: case 57: case 66: case 67: return "Pioggia gelata";
    case 65: case 82: return "Pioggia forte";
    case 80: case 81: return "Rovesci";
    case 96: case 99: return "Grandine";
    }
    switch (weather_sky(c)) {
    case Sky::Drizzle: return "Pioviggine";
    case Sky::Rain: return "Pioggia";
    case Sky::Snow: return "Neve";
    case Sky::Storm: return "Temporale";
    default: return "Nuvoloso";
    }
}
