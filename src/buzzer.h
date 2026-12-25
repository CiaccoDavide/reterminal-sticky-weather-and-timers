#pragma once
#include <cstdint>

void buzzer_init();
void buzzer_click();
// Rings by itself after delay_ms, even if the main task is busy. Negative = cancel.
void buzzer_schedule_alarm(int64_t delay_ms);
void buzzer_start_alarm();       // no effect if already ringing
void buzzer_stop_alarm();
bool buzzer_ringing();
