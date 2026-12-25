#include "input.h"
#include <algorithm>
#include <atomic>
#include "config.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "gfx.h"
#include "gt911.h"
#include "pin_config.h"

static constexpr char kTag[] = "input";
static constexpr gpio_num_t pin(int n) { return static_cast<gpio_num_t>(n); }
static constexpr struct { int gpio; Key key; } kButtons[3] = {
    {PIN_BTN_UP, Key::Up}, {PIN_BTN_DOWN, Key::Down}, {PIN_BTN_OK, Key::Ok}};

static QueueHandle_t s_queue;
static std::atomic<bool> s_want_touch{false}, s_touch_on{false}, s_ignore{true};
static std::atomic<uint32_t> s_rounds{0};     // completed passes of the input task
static i2c_master_bus_handle_t s_bus = nullptr;
static GT911 s_gt911;

static void touch_power_off()
{
    s_gt911.deinit();
    if (s_bus) { i2c_del_master_bus(s_bus); s_bus = nullptr; }
    gpio_set_level(pin(PIN_TOUCH_RST), 0);
    gpio_set_level(pin(PIN_TOUCH_EN), 0);
    // No pull-ups: they would feed the unpowered chip.
    for (int g : {PIN_TOUCH_SDA, PIN_TOUCH_SCL, PIN_TOUCH_INT}) {
        gpio_set_direction(pin(g), GPIO_MODE_DISABLE);
        gpio_set_pull_mode(pin(g), GPIO_FLOATING);
    }
}

static bool touch_power_on()
{
    gpio_set_level(pin(PIN_TOUCH_EN), 1);
    vTaskDelay(pdMS_TO_TICKS(250));
    i2c_master_bus_config_t bus = {};
    bus.i2c_port = I2C_NUM_0;
    bus.sda_io_num = pin(PIN_TOUCH_SDA);
    bus.scl_io_num = pin(PIN_TOUCH_SCL);
    bus.clk_source = I2C_CLK_SRC_DEFAULT;
    bus.glitch_ignore_cnt = 7;
    bus.flags.enable_internal_pullup = 1;
    if (i2c_new_master_bus(&bus, &s_bus) == ESP_OK &&
        s_gt911.begin(PIN_TOUCH_INT, PIN_TOUCH_RST, kScreenH, kScreenW, s_bus)) return true;
    ESP_LOGE(kTag, "Touch panel not found; buttons still work");
    touch_power_off();
    return false;
}

static void send(Key key, int x = 0, int y = 0)
{
    const InputEvent e = {key, static_cast<int16_t>(x), static_cast<int16_t>(y)};
    xQueueSend(s_queue, &e, 0);
}

static void input_task(void *)
{
    bool down[3] = {true, true, true};
    uint8_t stable[3] = {};
    bool touching = false, failed = false;
    while (true) {
        if (s_ignore.exchange(false)) std::fill(down, down + 3, true);
        for (int i = 0; i < 3; ++i) {
            const bool pressed = gpio_get_level(pin(kButtons[i].gpio)) == 0;
            stable[i] = pressed != down[i] ? stable[i] + 1 : 0;
            if (stable[i] < 2) continue;         // debounce: two equal readings
            stable[i] = 0;
            down[i] = pressed;
            if (pressed) send(kButtons[i].key);
        }
        if (!s_want_touch) failed = false;
        if (s_want_touch && !s_touch_on && !failed) {
            if (touch_power_on()) s_touch_on = true; else failed = true;
            touching = false;
        } else if (!s_want_touch && s_touch_on) {
            touch_power_off();
            s_touch_on = false;
        }
        if (s_touch_on) {
            GTPoint p = {};
            const int8_t count = s_gt911.read_points(&p, 1);
            if (count > 0 && !touching) {
                touching = true;
                // The controller reports x over 0..800 and y mirrored over 0..480.
                int x = std::clamp(p.x * kScreenW / kScreenH, 0, kScreenW - 1);
                int y = std::clamp((kScreenW - p.y) * kScreenH / kScreenW, 0, kScreenH - 1);
                if (kFlipScreen) { x = kScreenW - 1 - x; y = kScreenH - 1 - y; }
                ESP_LOGI(kTag, "Tap %d,%d", x, y);
                send(Key::Tap, x, y);
            } else if (count == 0 || count == -1) {
                touching = false;
            }
        }
        ++s_rounds;
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

void input_init()
{
    s_queue = xQueueCreate(16, sizeof(InputEvent));
    xTaskCreate(input_task, "input", 6144, nullptr, 6, nullptr);
}

void input_touch(bool on)
{
    s_want_touch = on;
    if (on) return;
    // The pass under way may still be powering the panel up; the one after it
    // is certain to have seen the request.
    const uint32_t start = s_rounds;
    while (s_rounds - start < 2) vTaskDelay(pdMS_TO_TICKS(10));
}

bool input_wait(InputEvent &event, uint32_t timeout_ms)
{
    return xQueueReceive(s_queue, &event, pdMS_TO_TICKS(timeout_ms)) == pdTRUE;
}

void input_ignore_held() { s_ignore = true; }
