#pragma once
#include <cstdint>

enum class Key : uint8_t { Up, Down, Ok, Tap };
struct InputEvent { Key key; int16_t x, y; };    // x, y: portrait position of a tap

void input_init();                 // buttons held now are ignored until released
void input_touch(bool on);         // off waits until the touch panel is unpowered
bool input_wait(InputEvent &event, uint32_t timeout_ms);
void input_ignore_held();          // after a wake-up: the waking press is not an event
