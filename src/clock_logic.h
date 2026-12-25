#pragma once
#include <cstddef>
#include <cstdint>

// The RTC chip counts whole seconds but does not drift much; the CPU clock has
// fine resolution but drifts in sleep. Returns the CPU time (ms) pulled just
// far enough to agree with the RTC second.
int64_t clock_reconcile_ms(int64_t cpu_ms, int64_t rtc_seconds);

// First automatic update strictly after `after` (UTC seconds, local slots).
int64_t next_weather_slot(int64_t after, const uint16_t *slots, size_t count);

// Local calendar date as yyyymmdd.
int32_t local_date(int64_t utc);
// yyyymmdd plus a number of days.
int32_t date_add(int32_t date, int days);
// 0 = Sunday.
int date_weekday(int32_t date);

// UTC calendar conversion, without depending on the TZ setting.
int64_t utc_from_civil(int year, int month, int day, int hour, int minute, int second);
