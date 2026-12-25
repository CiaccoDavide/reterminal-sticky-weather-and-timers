#include "clock.h"
#include <cstdlib>
#include <ctime>
#include <sys/time.h>
#include "board.h"
#include "clock_logic.h"
#include "config.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "pcf8563.h"
#include "pin_config.h"
#include "storage.h"

static constexpr char kTag[] = "clock";
static i2c_master_dev_handle_t s_rtc = nullptr;
static bool s_valid = false;

static void set_ms(int64_t ms)
{
    timeval tv = {};
    tv.tv_sec = ms / 1000;
    tv.tv_usec = ms % 1000 * 1000;
    settimeofday(&tv, nullptr);
}

int64_t clock_ms()
{
    timeval tv;
    gettimeofday(&tv, nullptr);
    return static_cast<int64_t>(tv.tv_sec) * 1000 + tv.tv_usec / 1000;
}

static bool read_rtc(int64_t &seconds)
{
    std::tm t = {};
    for (int attempt = 0; attempt < 3; ++attempt) {
        if (pcf8563_get_time(s_rtc, t)) {
            seconds = utc_from_civil(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec);
            return true;
        }
    }
    return false;
}

void clock_resync()
{
    int64_t rtc;
    if (!s_valid || !read_rtc(rtc)) return;
    const int64_t cpu = clock_ms(), fixed = clock_reconcile_ms(cpu, rtc);
    if (fixed != cpu) set_ms(fixed);
}

void clock_init()
{
    setenv("TZ", kTimezone, 1);
    tzset();
    i2c_device_config_t config = {};
    config.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    config.device_address = PCF8563_I2C_ADDR;
    config.scl_speed_hz = 400000;
    if (i2c_master_bus_add_device(board_sensor_bus(), &config, &s_rtc) != ESP_OK) return;
    int64_t rtc;
    // Trust the chip only if this firmware has set it (stock firmware may keep local time).
    s_valid = storage_clock_synced() && read_rtc(rtc);
    ESP_LOGI(kTag, "RTC %s", s_valid ? "valid" : "not set yet");
    clock_resync();
}

bool clock_valid() { return s_valid; }

void clock_store()
{
    // The chip takes whole seconds: write right at the start of one.
    const int64_t wait = 1000 - clock_ms() % 1000;
    vTaskDelay(pdMS_TO_TICKS(wait));
    const time_t now = static_cast<time_t>((clock_ms() + 100) / 1000);
    std::tm t = {};
    gmtime_r(&now, &t);
    const bool ok = pcf8563_set_time(s_rtc, t);
    pcf8563_disable_clkout(s_rtc);       // saves power
    if (ok) storage_set_clock_synced();
    else ESP_LOGE(kTag, "RTC write failed");
    s_valid = true;
}
