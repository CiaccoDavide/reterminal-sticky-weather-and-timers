#pragma once
#include <cstdint>
#include "driver/i2c_master.h"
#include "esp_err.h"

// Holds the power latch, enables charging, turns unused rails off, opens the sensor bus.
esp_err_t board_init();
i2c_master_bus_handle_t board_sensor_bus();
bool board_external_power();
int board_wake_current();              // before this wake, in 0.1 mA; negative = discharging

struct Battery { int percent; int remaining_raw; int voltage_mv; };   // -1 = unknown; raw = 0.1 mAh
Battery board_battery();

enum class WakeCause { Reset, Timer, Up, Down, Ok };
WakeCause board_wake_cause();

// Freezes output pins, then sleeps. 0 ms = until a button. Does not return.
[[noreturn]] void board_deep_sleep(int64_t ms);
// Returns the button that ended the sleep, or Timer.
WakeCause board_light_sleep(int64_t ms);
