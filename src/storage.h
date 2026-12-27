#pragma once
#include <cstdint>
#include "board.h"
#include "timers.h"
#include "ui.h"

void storage_init();
void storage_load_timers(TimerList &list);
void storage_save_timers(const TimerList &list);
Prefs storage_load_prefs();             // defaults if missing or damaged
void storage_save_prefs(const Prefs &prefs);
bool storage_clock_synced();
void storage_set_clock_synced();
// Battery history, to measure real consumption. Printed on the serial port at reset.
// At most one reading an hour. True if stored.
struct Usage { uint32_t awake_ms, light_sleep_ms; };     // since the last stored reading
bool storage_log_battery(int64_t utc, const Battery &battery, bool external, const Usage &usage);
void storage_print_battery_log();
// Raw state, for when the power is cut. False if missing or of another size.
bool storage_load_state(void *state, size_t size);
void storage_save_state(const void *state, size_t size);
