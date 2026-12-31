#include "net.h"
#include <cstring>
#include "clock.h"
#include "config.h"
#include "esp_crt_bundle.h"
#include "esp_event.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

#if __has_include("secrets.h")
#include "secrets.h"
#else
#warning "include/secrets.h is missing: using the example values, Wi-Fi will not work"
#include "secrets.example.h"
#endif

static constexpr char kTag[] = "net";
static constexpr EventBits_t kGotIp = 1;
static EventGroupHandle_t s_events;
static wifi_config_t s_config;
static bool s_stopping;

static void on_event(void *, esp_event_base_t base, int32_t id, void *data)
{
    if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        xEventGroupSetBits(s_events, kGotIp);
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED && !s_stopping) {
        ESP_LOGW(kTag, "Wi-Fi disconnected, reason %d", static_cast<wifi_event_sta_disconnected_t *>(data)->reason);
        // The router may have changed channel: search again from scratch.
        s_config.sta.channel = 0;
        s_config.sta.bssid_set = false;
        esp_wifi_set_config(WIFI_IF_STA, &s_config);
        esp_wifi_connect();
    }
}

static bool wifi_on(NetCache &cache)
{
    static bool ready = false;
    if (!ready) {
        s_events = xEventGroupCreate();
        ESP_ERROR_CHECK(esp_netif_init());
        ESP_ERROR_CHECK(esp_event_loop_create_default());
        esp_netif_create_default_wifi_sta();
        esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, nullptr);
        esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, nullptr);
        ready = true;
    }
    s_stopping = false;
    xEventGroupClearBits(s_events, kGotIp);
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    if (esp_wifi_init(&init) != ESP_OK) return false;
    esp_wifi_set_storage(WIFI_STORAGE_RAM);
    esp_wifi_set_mode(WIFI_MODE_STA);
    memset(&s_config, 0, sizeof(s_config));
    strlcpy(reinterpret_cast<char *>(s_config.sta.ssid), WIFI_SSID, sizeof(s_config.sta.ssid));
    strlcpy(reinterpret_cast<char *>(s_config.sta.password), WIFI_PASSWORD, sizeof(s_config.sta.password));
    s_config.sta.threshold.authmode = sizeof(WIFI_PASSWORD) > 1 ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
    s_config.sta.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;
    if (cache.channel) {
        s_config.sta.channel = cache.channel;
        memcpy(s_config.sta.bssid, cache.bssid, 6);
        s_config.sta.bssid_set = true;
    }
    esp_wifi_set_config(WIFI_IF_STA, &s_config);
    if (esp_wifi_start() != ESP_OK) return false;
    const bool ok = xEventGroupWaitBits(s_events, kGotIp, pdFALSE, pdTRUE, pdMS_TO_TICKS(kWifiTimeoutMs)) & kGotIp;
    wifi_ap_record_t ap;
    cache.channel = 0;
    if (ok && esp_wifi_sta_get_ap_info(&ap) == ESP_OK) {
        memcpy(cache.bssid, ap.bssid, 6);
        cache.channel = ap.primary;
    }
    return ok;
}

static void wifi_off()
{
    s_stopping = true;
    esp_wifi_disconnect();
    esp_wifi_stop();
    esp_wifi_deinit();
}

static bool download(char *buffer, size_t size)
{
    esp_http_client_config_t config = {};
    config.url = "https://api.open-meteo.com/v1/forecast?latitude=" LATITUDE "&longitude=" LONGITUDE
                 "&current=temperature_2m,weather_code,is_day"
                 "&hourly=temperature_2m,weather_code,precipitation_probability,is_day&forecast_hours=72"
                 "&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max"
                 "&timezone=auto&forecast_days=10";
    config.crt_bundle_attach = esp_crt_bundle_attach;
    config.timeout_ms = 8000;
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) return false;
    size_t used = 0;
    bool ok = false;
    if (esp_http_client_open(client, 0) == ESP_OK && esp_http_client_fetch_headers(client) >= 0) {
        int n;
        while (used < size - 1 && (n = esp_http_client_read(client, buffer + used, size - 1 - used)) > 0) used += n;
        const int status = esp_http_client_get_status_code(client);
        ok = status == 200 && used > 0;
        ESP_LOGI(kTag, "HTTP %d, %u bytes", status, static_cast<unsigned>(used));
    }
    buffer[used] = 0;
    esp_http_client_close(client);
    esp_http_client_cleanup(client);
    return ok;
}

NetResult net_update(Weather &weather, NetCache &cache, bool sync_time)
{
    NetResult result = {};
    const int64_t start = esp_timer_get_time();
    if (wifi_on(cache)) {
        const int64_t offset = clock_ms() - esp_timer_get_time() / 1000;
        if (sync_time) {
            esp_sntp_config_t sntp = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
            sync_time = esp_netif_sntp_init(&sntp) == ESP_OK;
        }
        static char body[8192];            // a reply is about 3.4 KB
        const bool got = download(body, sizeof(body));
        if (sync_time) {
            result.time_ok = esp_netif_sntp_sync_wait(pdMS_TO_TICKS(5000)) == ESP_OK;
            esp_netif_sntp_deinit();
            // Also when late: whatever happened to the clock is measured here.
            result.clock_shift_ms = clock_ms() - esp_timer_get_time() / 1000 - offset;
        }
        result.weather_ok = got && weather_parse(body, clock_ms() / 1000, weather);
    }
    wifi_off();
    if (result.time_ok) clock_store();
    ESP_LOGI(kTag, "Update: weather %s, time %s, %lld ms", result.weather_ok ? "ok" : "failed",
             result.time_ok ? "ok" : sync_time ? "failed" : "skipped", (esp_timer_get_time() - start) / 1000);
    return result;
}
