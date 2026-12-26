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
void storage_log_battery(int64_t utc, const Battery &battery, bool external);
void storage_print_battery_log();
