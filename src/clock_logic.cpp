#include "clock_logic.h"
#include <ctime>

int64_t clock_reconcile_ms(int64_t cpu_ms, int64_t rtc_seconds)
{
    const int64_t low = rtc_seconds * 1000;
    const int64_t high = low + 999;
    return cpu_ms < low ? low : cpu_ms > high ? high : cpu_ms;
}

static int64_t days_from_civil(int y, int m, int d)
{
    y -= m <= 2;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const int yoe = y - era * 400;
    const int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return static_cast<int64_t>(era) * 146097 + doe - 719468;
}

int64_t utc_from_civil(int year, int month, int day, int hour, int minute, int second)
{
    return days_from_civil(year, month, day) * 86400 + hour * 3600 + minute * 60 + second;
}

int64_t next_weather_slot(int64_t after, const uint16_t *slots, size_t count)
{
    for (int day = 0; day < 3; ++day) {
        for (size_t i = 0; i < count; ++i) {
            time_t base = static_cast<time_t>(after);
            struct tm t;
            localtime_r(&base, &t);
            t.tm_mday += day;
            t.tm_hour = slots[i] / 60;
            t.tm_min = slots[i] % 60;
            t.tm_sec = 0;
            t.tm_isdst = -1;
            const int64_t candidate = mktime(&t);
            if (candidate > after) return candidate;
        }
    }
    return after + 6 * 3600;
}

int32_t local_date(int64_t utc)
{
    const time_t value = static_cast<time_t>(utc);
    struct tm t;
    localtime_r(&value, &t);
    return (t.tm_year + 1900) * 10000 + (t.tm_mon + 1) * 100 + t.tm_mday;
}

int32_t date_add(int32_t date, int days)
{
    const time_t value = static_cast<time_t>(
        (days_from_civil(date / 10000, date / 100 % 100, date % 100) + days) * 86400);
    struct tm t;
    gmtime_r(&value, &t);
    return (t.tm_year + 1900) * 10000 + (t.tm_mon + 1) * 100 + t.tm_mday;
}

int date_weekday(int32_t date)
{
    const int64_t days = days_from_civil(date / 10000, date / 100 % 100, date % 100);
    return static_cast<int>(((days + 4) % 7 + 7) % 7);
}
