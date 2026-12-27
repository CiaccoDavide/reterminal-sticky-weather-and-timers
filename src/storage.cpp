#include "storage.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"

static nvs_handle_t s_nvs;

struct Sample {
    uint32_t utc;
    uint16_t remaining_raw, voltage_mv;
    uint16_t awake_s, light_s;
    uint8_t external, pad[3];
};
struct History { uint32_t next; Sample items[64]; };

void storage_init()
{
    esp_err_t result = nvs_flash_init();
    if (result == ESP_ERR_NVS_NO_FREE_PAGES || result == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        result = nvs_flash_init();
    }
    ESP_ERROR_CHECK(result);
    ESP_ERROR_CHECK(nvs_open("sticky", NVS_READWRITE, &s_nvs));
    for (const char *old : {"timers", "battery", "battery2"}) nvs_erase_key(s_nvs, old);     // of earlier versions
}

void storage_load_timers(TimerList &list)
{
    size_t size = sizeof(list);
    if (nvs_get_blob(s_nvs, "timers2", &list, &size) != ESP_OK || size != sizeof(list)) list = TimerList{};
    timers_sanitize(list);
}

void storage_save_timers(const TimerList &list)
{
    if (nvs_set_blob(s_nvs, "timers2", &list, sizeof(list)) != ESP_OK || nvs_commit(s_nvs) != ESP_OK)
        ESP_LOGE("storage", "Timers not saved");
}

Prefs storage_load_prefs()
{
    Prefs p;
    size_t size = sizeof(p);
    if (nvs_get_blob(s_nvs, "prefs", &p, &size) != ESP_OK || size != sizeof(p) || !prefs_valid(p)) return prefs_default();
    return p;
}

void storage_save_prefs(const Prefs &p)
{
    if (nvs_set_blob(s_nvs, "prefs", &p, sizeof(p)) != ESP_OK || nvs_commit(s_nvs) != ESP_OK)
        ESP_LOGE("storage", "Settings not saved");
}

bool storage_clock_synced()
{
    uint8_t v = 0;
    return nvs_get_u8(s_nvs, "synced", &v) == ESP_OK && v == 1;
}

void storage_set_clock_synced()
{
    if (storage_clock_synced()) return;
    nvs_set_u8(s_nvs, "synced", 1);
    nvs_commit(s_nvs);
}

static void load(History &h)
{
    size_t size = sizeof(h);
    if (nvs_get_blob(s_nvs, "battery3", &h, &size) != ESP_OK || size != sizeof(h)) memset(&h, 0, sizeof(h));
}

bool storage_log_battery(int64_t utc, const Battery &b, bool external, const Usage &usage)
{
    if (b.remaining_raw < 0) return false;
    static History h;
    load(h);
    if (h.next) {                          // at most hourly, unless the cable was moved
        const Sample &last = h.items[(h.next - 1) % 64];
        if (utc >= last.utc && utc - last.utc < 3600 && last.external == external) return false;
    }
    Sample &s = h.items[h.next++ % 64];
    s = {};
    s.utc = static_cast<uint32_t>(utc);
    s.remaining_raw = static_cast<uint16_t>(b.remaining_raw);
    s.voltage_mv = static_cast<uint16_t>(b.voltage_mv < 0 ? 0 : b.voltage_mv);
    s.external = external;
    s.awake_s = static_cast<uint16_t>(std::min<uint32_t>(usage.awake_ms / 1000, 65535));
    s.light_s = static_cast<uint16_t>(std::min<uint32_t>(usage.light_sleep_ms / 1000, 65535));
    return nvs_set_blob(s_nvs, "battery3", &h, sizeof(h)) == ESP_OK && nvs_commit(s_nvs) == ESP_OK;
}

void storage_print_battery_log()
{
    static History h;
    load(h);
    printf("battery log: utc,remaining_mAh,mV,external,awake_s,light_sleep_s\n");
    for (uint32_t i = h.next > 64 ? h.next - 64 : 0; i < h.next; ++i) {
        const Sample &s = h.items[i % 64];
        printf("%lu,%.1f,%u,%u,%u,%u\n", static_cast<unsigned long>(s.utc), s.remaining_raw / 10.0, s.voltage_mv,
               s.external, s.awake_s, s.light_s);
    }
}

bool storage_load_state(void *state, size_t size)
{
    size_t found = size;
    return nvs_get_blob(s_nvs, "state", state, &found) == ESP_OK && found == size;
}

void storage_save_state(const void *state, size_t size)
{
    if (nvs_set_blob(s_nvs, "state", state, size) != ESP_OK || nvs_commit(s_nvs) != ESP_OK)
        ESP_LOGE("storage", "State not saved");
}
