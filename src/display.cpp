// Adapted from Seeed's dashboard example (MIT), reduced to 1 bit per pixel.
#include "display.h"
#include <new>
#include "config.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "epaper_panel.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "pin_config.h"
#include "sticky_sht40.h"

static constexpr char kTag[] = "display";
static constexpr unsigned kPartialLimit = 20;
static seeed_epaper_panel_handle_t s_panel = nullptr;
static uint8_t *s_frame = nullptr;
static Gfx *s_gfx = nullptr;
static unsigned s_partials = 0;
static bool s_need_full = true;

esp_err_t display_init()
{
    vTaskDelay(pdMS_TO_TICKS(20));
    spi_bus_config_t bus = {};
    bus.mosi_io_num = PIN_EPD_MOSI;
    bus.miso_io_num = PIN_EPD_MISO;
    bus.sclk_io_num = PIN_EPD_CLK;
    // Unused lines must be -1: zero would claim GPIO0, the sensor bus clock.
    bus.quadwp_io_num = bus.quadhd_io_num = -1;
    bus.data4_io_num = bus.data5_io_num = bus.data6_io_num = bus.data7_io_num = -1;
    bus.max_transfer_sz = kFrameBytes;
    ESP_RETURN_ON_ERROR(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO), kTag, "spi bus");

    spi_device_interface_config_t dev = {};
    dev.clock_speed_hz = 10 * 1000 * 1000;
    dev.spics_io_num = PIN_EPD_CS;
    dev.flags = SPI_DEVICE_HALFDUPLEX | SPI_DEVICE_3WIRE;
    dev.queue_size = 4;
    spi_device_handle_t spi;
    ESP_RETURN_ON_ERROR(spi_bus_add_device(SPI2_HOST, &dev, &spi), kTag, "spi device");

    seeed_epaper_panel_config_t config = {};
    config.spi_handle = spi;
    config.pin_cs = static_cast<gpio_num_t>(PIN_EPD_CS);
    config.pin_dc = static_cast<gpio_num_t>(PIN_EPD_DC);
    config.pin_rst = static_cast<gpio_num_t>(PIN_EPD_RST);
    config.pin_busy = static_cast<gpio_num_t>(PIN_EPD_BUSY);
    config.pin_enable = GPIO_NUM_NC;
    config.busy_timeout_ms = 30000;
    config.reset_low_ms = 20;
    config.reset_high_ms = 10;
    config.busy_level = 0;
    config.busy_level_valid = true;
    config.enable_level = 1;
    config.enable_level_valid = true;
    config.mirror_x = true;
    ESP_RETURN_ON_ERROR(seeed_epaper_new_panel(SEEED_EPAPER_PANEL_SSD1677, &config, &s_panel), kTag, "panel");
    seeed_epaper_panel_model_t model;
    if (seeed_epaper_panel_get_model(s_panel, &model) == ESP_OK)
        ESP_LOGI(kTag, "Controller: %s", model == SEEED_EPAPER_PANEL_SSD2677 ? "SSD2677" : "SSD1677");

    s_frame = static_cast<uint8_t *>(heap_caps_malloc(kFrameBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!s_frame) s_frame = static_cast<uint8_t *>(heap_caps_malloc(kFrameBytes, MALLOC_CAP_8BIT));
    if (!s_frame) return ESP_ERR_NO_MEM;
    static Gfx gfx(s_frame, kFlipScreen, kInvertColors);
    s_gfx = &gfx;

    Sht40Reading room = {};
    if (sticky_sht40_read(room) == ESP_OK) seeed_epaper_panel_set_external_temperature(s_panel, room.temperature_c);
    return ESP_OK;
}

Gfx &display_gfx() { return *s_gfx; }

static esp_err_t refresh(seeed_epaper_refresh_mode_t mode)
{
    const seeed_epaper_area_t all = {0, 0, kScreenH, kScreenW};
    const int64_t start = esp_timer_get_time();
    const esp_err_t result = seeed_epaper_panel_refresh_area(
        s_panel, &all, s_frame, kPanelStride, SEEED_EPAPER_PIXEL_FORMAT_MONO1_MSB, mode);
    s_need_full = result != ESP_OK;
    const bool full = mode == SEEED_EPAPER_REFRESH_FULL;
    s_partials = full ? 0 : s_partials + 1;
    ESP_LOGI(kTag, "%s refresh: %s, %lld ms", full ? "Full" : "Partial", esp_err_to_name(result),
             (esp_timer_get_time() - start) / 1000);
    return result;
}

esp_err_t display_full() { return refresh(SEEED_EPAPER_REFRESH_FULL); }

esp_err_t display_partial()
{
    return refresh(s_need_full || s_partials >= kPartialLimit ? SEEED_EPAPER_REFRESH_FULL
                                                              : SEEED_EPAPER_REFRESH_PARTIAL);
}

void display_standby()
{
    if (!s_need_full && seeed_epaper_panel_standby(s_panel) != ESP_OK) s_need_full = true;
}

void display_sleep()
{
    if (seeed_epaper_panel_sleep(s_panel) != ESP_OK) ESP_LOGW(kTag, "Panel sleep failed");
}
