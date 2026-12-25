#include "buzzer.h"
#include <atomic>
#include "config.h"
#include "driver/ledc.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "pin_config.h"

static TaskHandle_t s_task;
static esp_timer_handle_t s_timer;
static std::atomic<bool> s_ringing{false};
static std::atomic<bool> s_click{false};

static void tone(uint32_t hz)
{
    if (hz) ledc_set_freq(LEDC_LOW_SPEED_MODE, LEDC_TIMER_0, hz);
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, hz ? 512 : 0);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

// Stoppable wait: a notification ends it early.
static void pause_ms(uint32_t ms) { ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(ms)); }

static void buzzer_task(void *)
{
    while (true) {
        if (!s_ringing && !s_click) ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        if (s_click.exchange(false) && !s_ringing) {
            tone(kAlarmToneAHz);
            vTaskDelay(pdMS_TO_TICKS(15));
            tone(0);
        }
        const int64_t end = esp_timer_get_time() + kAlarmSeconds * 1000000LL;
        while (s_ringing && esp_timer_get_time() < end) {
            for (int i = 0; i < 4 && s_ringing; ++i) {
                tone(i % 2 ? kAlarmToneBHz : kAlarmToneAHz);
                pause_ms(110);
                tone(0);
                if (s_ringing) pause_ms(70);
            }
            if (s_ringing) pause_ms(600);
        }
        s_ringing = false;
        tone(0);
    }
}

void buzzer_start_alarm()
{
    if (!s_ringing.exchange(true)) xTaskNotifyGive(s_task);
}

void buzzer_init()
{
    ledc_timer_config_t timer = {};
    timer.speed_mode = LEDC_LOW_SPEED_MODE;
    timer.timer_num = LEDC_TIMER_0;
    timer.duty_resolution = LEDC_TIMER_10_BIT;
    timer.freq_hz = kAlarmToneAHz;
    timer.clk_cfg = LEDC_AUTO_CLK;
    ESP_ERROR_CHECK(ledc_timer_config(&timer));
    ledc_channel_config_t channel = {};
    channel.gpio_num = PIN_BUZZER;
    channel.speed_mode = LEDC_LOW_SPEED_MODE;
    channel.channel = LEDC_CHANNEL_0;
    channel.timer_sel = LEDC_TIMER_0;
    ESP_ERROR_CHECK(ledc_channel_config(&channel));
    xTaskCreate(buzzer_task, "buzzer", 3072, nullptr, 10, &s_task);
    esp_timer_create_args_t args = {};
    args.callback = [](void *) { buzzer_start_alarm(); };
    args.name = "alarm";
    ESP_ERROR_CHECK(esp_timer_create(&args, &s_timer));
}

void buzzer_click() { s_click = true; xTaskNotifyGive(s_task); }

void buzzer_schedule_alarm(int64_t delay_ms)
{
    esp_timer_stop(s_timer);
    if (delay_ms >= 0) esp_timer_start_once(s_timer, delay_ms * 1000 + 1);
}

void buzzer_stop_alarm()
{
    if (s_ringing.exchange(false)) xTaskNotifyGive(s_task);
}

bool buzzer_ringing() { return s_ringing; }
