#include "board.h"
#include <cstdio>
#include "bq27220.h"
#include "driver/gpio.h"
#include "driver/rtc_io.h"
#include "driver/uart.h"
#include "esp_check.h"
#include "esp_intr_alloc.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_sleep.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "pin_config.h"
#include "sticky_battery_display.h"

namespace {

constexpr char kTag[] = "board";
constexpr gpio_num_t pin(int n) { return static_cast<gpio_num_t>(n); }

i2c_master_bus_handle_t s_bus = nullptr;
i2c_master_dev_handle_t s_gauge = nullptr;

struct Output { int gpio; int level; };
// Levels at start-up. The first two take the power latch: a rising edge on LOCK
// stores the level of HOLD, so their order matters.
constexpr Output kOutputs[] = {
    {PIN_POWER_HOLD, 1}, {PIN_POWER_LOCK, 1}, {PIN_BAT_CHG_EN, 0},   // charger enable is active low
    {PIN_EPD_EN, 1}, {PIN_SD_EN, 0}, {PIN_MIC_EN, 0},
    {PIN_TOUCH_EN, 0}, {PIN_TOUCH_RST, 0}, {PIN_BUZZER, 0},
};
// Frozen in sleep as well, so the display controller is not reset by accident.
constexpr int kDisplayControl[] = {PIN_EPD_RST, PIN_EPD_CS, PIN_EPD_DC};
constexpr struct { int gpio; WakeCause cause; } kButtons[] = {
    {PIN_BTN_UP, WakeCause::Up}, {PIN_BTN_DOWN, WakeCause::Down}, {PIN_BTN_OK, WakeCause::Ok}};

// gpio_config, not just gpio_set_direction: pins 39-42 start as JTAG pins and
// only gpio_config connects them to the GPIO outputs.
void make_output(int gpio)
{
    gpio_config_t out = {};
    out.pin_bit_mask = 1ULL << gpio;
    out.mode = GPIO_MODE_OUTPUT;
    ESP_ERROR_CHECK(gpio_config(&out));
}

void hold_outputs(bool on)
{
    for (const Output &o : kOutputs) on ? gpio_hold_en(pin(o.gpio)) : gpio_hold_dis(pin(o.gpio));
    for (int g : kDisplayControl) on ? gpio_hold_en(pin(g)) : gpio_hold_dis(pin(g));
}

// Waits for released buttons, up to 5 s. Returns the mask of the released
// ones, so that a stuck button cannot wake the device over and over.
uint64_t released_buttons()
{
    const int64_t deadline = esp_timer_get_time() + 5000000;
    int64_t quiet_since = esp_timer_get_time();
    while (true) {
        uint64_t mask = 0;
        for (const auto &b : kButtons) if (gpio_get_level(pin(b.gpio))) mask |= 1ULL << b.gpio;
        const int64_t now = esp_timer_get_time();
        if (__builtin_popcountll(mask) != 3) quiet_since = now;
        if (now - quiet_since > 60000 || now > deadline) return mask;
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

}  // namespace

esp_err_t board_init()
{
    // First of all: until the latch is taken, only the pressed button keeps the power on.
    // Set each level before releasing its hold.
    for (const Output &o : kOutputs) {
        gpio_set_level(pin(o.gpio), o.level);
        make_output(o.gpio);
    }
    for (int g : kDisplayControl) {
        gpio_set_level(pin(g), g != PIN_EPD_DC);
        make_output(g);
    }
    gpio_deep_sleep_hold_dis();
    hold_outputs(false);
    ESP_LOGI(kTag, "Power latched %lld ms after start", esp_timer_get_time() / 1000);

    gpio_config_t in = {};
    in.mode = GPIO_MODE_INPUT;
    in.pin_bit_mask = 1ULL << PIN_EXTERNAL_POWER;
    ESP_RETURN_ON_ERROR(gpio_config(&in), kTag, "power detect");
    for (const auto &b : kButtons) rtc_gpio_deinit(pin(b.gpio));
    in.pin_bit_mask = (1ULL << PIN_BTN_UP) | (1ULL << PIN_BTN_DOWN) | (1ULL << PIN_BTN_OK);
    in.pull_up_en = GPIO_PULLUP_ENABLE;
    ESP_RETURN_ON_ERROR(gpio_config(&in), kTag, "buttons");

    ESP_RETURN_ON_ERROR(gpio_install_isr_service(ESP_INTR_FLAG_IRAM), kTag, "isr service");

    if (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_UNDEFINED) vTaskDelay(pdMS_TO_TICKS(100));

    i2c_master_bus_config_t bus = {};
    bus.i2c_port = I2C_NUM_1;
    bus.sda_io_num = pin(PIN_SENSOR_SDA);
    bus.scl_io_num = pin(PIN_SENSOR_SCL);
    bus.clk_source = I2C_CLK_SRC_DEFAULT;
    bus.glitch_ignore_cnt = 7;
    bus.flags.enable_internal_pullup = 1;
    ESP_RETURN_ON_ERROR(i2c_new_master_bus(&bus, &s_bus), kTag, "sensor bus");

    i2c_device_config_t gauge = {};
    gauge.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    gauge.device_address = BQ27220_I2C_ADDR;
    gauge.scl_speed_hz = 400000;
    ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(s_bus, &gauge, &s_gauge), kTag, "gauge");
    return ESP_OK;
}

i2c_master_bus_handle_t board_sensor_bus() { return s_bus; }
bool board_external_power() { return gpio_get_level(pin(PIN_EXTERNAL_POWER)) != 0; }

Battery board_battery()
{
    uint16_t soc, remaining, voltage, design;
    Battery b = {-1, -1, -1};
    if (!s_gauge || !bq27220_read_state_of_charge(s_gauge, soc)) return b;
    if (bq27220_read_remaining_capacity_mah(s_gauge, remaining)) b.remaining_raw = remaining;
    if (bq27220_read_voltage_mv(s_gauge, voltage)) b.voltage_mv = voltage;
    const int design_raw = bq27220_read_word(s_gauge, 0x3C, design) ? design : -1;
    b.percent = sticky_battery_display::percent(soc, design_raw, b.remaining_raw);
    return b;
}

WakeCause board_wake_cause()
{
    const auto cause = esp_sleep_get_wakeup_cause();
    if (cause == ESP_SLEEP_WAKEUP_TIMER) return WakeCause::Timer;
    if (cause != ESP_SLEEP_WAKEUP_EXT1) return WakeCause::Reset;
    const uint64_t mask = esp_sleep_get_ext1_wakeup_status();
    for (const auto &b : kButtons) if (mask & (1ULL << b.gpio)) return b.cause;
    return WakeCause::Ok;
}

// Releases the power latch, as in Seeed's demo_power.cpp. On battery the power ends here.
static void release_latch()
{
    gpio_set_level(pin(PIN_POWER_HOLD), 0);
    for (int level : {0, 1, 0}) {
        gpio_set_level(pin(PIN_POWER_LOCK), level);
        esp_rom_delay_us(10);
    }
    vTaskDelay(pdMS_TO_TICKS(250));
}

void board_off()
{
    const uint64_t mask = released_buttons();
    ESP_LOGI(kTag, "Switching off");
    fflush(stdout);
    uart_wait_tx_idle_polling(UART_NUM_0);
    release_latch();

    // Still here: USB powers the board. Sleep with the latch released, so that
    // unplugging the cable switches it off.
    for (const auto &b : kButtons) rtc_gpio_pullup_en(pin(b.gpio));
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    if (mask) ESP_ERROR_CHECK(esp_sleep_enable_ext1_wakeup_io(mask, ESP_EXT1_WAKEUP_ANY_LOW));
    if (!mask) esp_sleep_enable_timer_wakeup(3600LL * 1000000);      // all buttons stuck: look again later
    ESP_LOGI(kTag, "Still powered: deep sleep until a button is pressed");
    fflush(stdout);
    uart_wait_tx_idle_polling(UART_NUM_0);
    hold_outputs(true);
    gpio_deep_sleep_hold_en();
    esp_deep_sleep_start();
}

WakeCause board_light_sleep(int64_t ms)
{
    if (ms <= 0) return WakeCause::Timer;
    const uint64_t mask = released_buttons();
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    for (const auto &b : kButtons) {
        if (!(mask & (1ULL << b.gpio))) continue;
        gpio_sleep_sel_dis(pin(b.gpio));
        gpio_wakeup_enable(pin(b.gpio), GPIO_INTR_LOW_LEVEL);
    }
    esp_sleep_enable_gpio_wakeup();
    esp_sleep_enable_timer_wakeup(ms * 1000);
    fflush(stdout);
    uart_wait_tx_idle_polling(UART_NUM_0);
    hold_outputs(true);
    const esp_err_t slept = esp_light_sleep_start();
    WakeCause result = WakeCause::Timer;
    if (slept == ESP_OK && esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_GPIO) {
        result = WakeCause::Ok;
        for (const auto &b : kButtons)
            if ((mask & (1ULL << b.gpio)) && !gpio_get_level(pin(b.gpio))) { result = b.cause; break; }
    }
    hold_outputs(false);
    for (const auto &b : kButtons) gpio_wakeup_disable(pin(b.gpio));
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    return result;
}
