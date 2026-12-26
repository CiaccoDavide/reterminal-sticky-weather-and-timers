#pragma once
#include <cstdint>

constexpr int kMaxTimers = 6;
constexpr int8_t kCustomTimer = -1;

enum class TimerState : uint8_t { Empty = 0, Running, Expired };

struct Timer {
    int64_t end_ms;      // UTC milliseconds
    TimerState state;
    int8_t preset;       // index in kPresets, or kCustomTimer
    uint16_t minutes;    // full duration
};

// Plain data: stored as is in flash.
struct TimerList {
    Timer items[kMaxTimers];   // running by end time, then expired, then empty
};

// False when all places hold running timers. An expired one makes room.
bool timers_add(TimerList &list, int8_t preset, uint16_t minutes, int64_t end_ms);
void timers_remove(TimerList &list, int index);
// Marks due timers and returns how many have just expired.
int timers_expire(TimerList &list, int64_t now_ms);
// Drops expired timers older than max_age_ms. True if the list changed.
bool timers_purge(TimerList &list, int64_t now_ms, int64_t max_age_ms);
int timers_running(const TimerList &list);
// End of the next running timer, or -1.
int64_t timers_next_end(const TimerList &list);
// Keeps the remaining durations when the clock is corrected.
void timers_shift(TimerList &list, int64_t delta_ms);
int timer_minutes_left(const Timer &timer, int64_t now_ms);
// Repairs data loaded from flash.
void timers_sanitize(TimerList &list);
