#pragma once
#include "esp_err.h"
#include "gfx.h"

esp_err_t display_init();
Gfx &display_gfx();
esp_err_t display_full();       // clean, flashing refresh
esp_err_t display_partial();    // quick; becomes full when the panel needs it
void display_standby();         // before light sleep
void display_sleep();           // before deep sleep
