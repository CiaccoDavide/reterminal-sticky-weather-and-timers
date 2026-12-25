#pragma once
#include <cstdint>

void clock_init();                     // system time from the RTC chip
void clock_resync();                   // correct sleep drift, after light sleep
int64_t clock_ms();                    // UTC milliseconds
bool clock_valid();                    // true once set from the network
void clock_store();                    // system time (just synced) to the RTC chip
