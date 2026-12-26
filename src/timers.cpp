#include "timers.h"
#include <algorithm>

static void sort_list(TimerList &list)
{
    std::stable_sort(list.items, list.items + kMaxTimers, [](const Timer &a, const Timer &b) {
        const auto rank = [](const Timer &t) {
            return t.state == TimerState::Running ? 0 : t.state == TimerState::Expired ? 1 : 2;
        };
        if (rank(a) != rank(b)) return rank(a) < rank(b);
        if (a.state == TimerState::Expired) return a.end_ms > b.end_ms;   // newest first
        return a.state == TimerState::Running && a.end_ms < b.end_ms;
    });
}

bool timers_add(TimerList &list, int8_t preset, uint16_t minutes, int64_t end_ms)
{
    // Sorted: the last place is empty, or the oldest expired, or running.
    Timer &slot = list.items[kMaxTimers - 1];
    if (slot.state == TimerState::Running) return false;
    slot.end_ms = end_ms;
    slot.state = TimerState::Running;
    slot.preset = preset;
    slot.minutes = minutes;
    sort_list(list);
    return true;
}

void timers_remove(TimerList &list, int index)
{
    if (index < 0 || index >= kMaxTimers) return;
    list.items[index] = Timer{};
    sort_list(list);
}

int timers_expire(TimerList &list, int64_t now_ms)
{
    int count = 0;
    for (Timer &t : list.items) {
        if (t.state == TimerState::Running && t.end_ms <= now_ms) {
            t.state = TimerState::Expired;
            ++count;
        }
    }
    if (count) sort_list(list);
    return count;
}

bool timers_purge(TimerList &list, int64_t now_ms, int64_t max_age_ms)
{
    bool changed = false;
    for (Timer &t : list.items) {
        if (t.state == TimerState::Expired && now_ms - t.end_ms > max_age_ms) {
            t = Timer{};
            changed = true;
        }
    }
    if (changed) sort_list(list);
    return changed;
}

int timers_running(const TimerList &list)
{
    return static_cast<int>(std::count_if(list.items, list.items + kMaxTimers, [](const Timer &t) {
        return t.state == TimerState::Running;
    }));
}

int64_t timers_next_end(const TimerList &list)
{
    return list.items[0].state == TimerState::Running ? list.items[0].end_ms : -1;
}

void timers_shift(TimerList &list, int64_t delta_ms)
{
    for (Timer &t : list.items) {
        if (t.state != TimerState::Empty) t.end_ms += delta_ms;
    }
}

int timer_minutes_left(const Timer &timer, int64_t now_ms)
{
    const int64_t left = timer.end_ms - now_ms;
    return left <= 0 ? 0 : static_cast<int>((left + 59999) / 60000);
}

void timers_sanitize(TimerList &list)
{
    for (Timer &t : list.items) {
        if (t.state != TimerState::Running && t.state != TimerState::Expired) t = Timer{};
        if (t.preset < kCustomTimer || t.preset > 5) t.preset = kCustomTimer;
    }
    sort_list(list);
}
