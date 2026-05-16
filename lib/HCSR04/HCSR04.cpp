#include "HCSR04.h"

#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"

static const char *SENSOR_TAG = "SMART_TRASHCAN";

HCSR04::HCSR04(const Config &config) : config_(config) {}

esp_err_t HCSR04::init()
{
    gpio_config_t trig_cfg = {};
    trig_cfg.pin_bit_mask = 1ULL << config_.trig_gpio;
    trig_cfg.mode = GPIO_MODE_OUTPUT;
    trig_cfg.pull_up_en = GPIO_PULLUP_DISABLE;
    trig_cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
    trig_cfg.intr_type = GPIO_INTR_DISABLE;
    esp_err_t err = gpio_config(&trig_cfg);
    if (err != ESP_OK)
    {
        return err;
    }
    gpio_set_level(config_.trig_gpio, 0);

    gpio_config_t echo_cfg = {};
    echo_cfg.pin_bit_mask = 1ULL << config_.echo_gpio;
    echo_cfg.mode = GPIO_MODE_INPUT;
    echo_cfg.pull_up_en = GPIO_PULLUP_DISABLE;
    echo_cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
    echo_cfg.intr_type = GPIO_INTR_DISABLE;
    err = gpio_config(&echo_cfg);
    if (err != ESP_OK)
    {
        return err;
    }

    distance_queue_ = xQueueCreate(1, sizeof(int32_t));
    if (distance_queue_ == nullptr)
    {
        return ESP_ERR_NO_MEM;
    }

    return ESP_OK;
}

esp_err_t HCSR04::start()
{
    if (distance_queue_ == nullptr)
    {
        return ESP_ERR_INVALID_STATE;
    }

    // Create a dedicated RTOS task for continuous measurements.
    BaseType_t created = xTaskCreate(
        &HCSR04::taskEntry,
        "hcsr04_task",
        config_.task_stack_bytes,
        this,
        config_.task_priority,
        &task_handle_);

    if (created != pdPASS)
    {
        return ESP_FAIL;
    }

    return ESP_OK;
}

bool HCSR04::getLatestDistance(int32_t *distance_cm, TickType_t timeout_ticks)
{
    if (distance_queue_ == nullptr || distance_cm == nullptr)
    {
        return false;
    }

    return xQueuePeek(distance_queue_, distance_cm, timeout_ticks) == pdTRUE;
}

void HCSR04::taskEntry(void *arg)
{
    auto *self = static_cast<HCSR04 *>(arg);
    self->taskLoop();
}

void HCSR04::taskLoop()
{
    while (true)
    {
        int32_t distance_cm = 0;
        if (measureOnce(&distance_cm))
        {
            // Thread-safe handoff of the most recent sample.
            xQueueOverwrite(distance_queue_, &distance_cm);
        }

        // HC-SR04 recommends intervals longer than 60 ms; 500 ms keeps this task safe and readable.
        vTaskDelay(pdMS_TO_TICKS(config_.sample_period_ms));
    }
}

bool HCSR04::measureOnce(int32_t *distance_cm)
{
    if (distance_cm == nullptr)
    {
        return false;
    }

    gpio_set_level(config_.trig_gpio, 0);
    esp_rom_delay_us(2);

    gpio_set_level(config_.trig_gpio, 1);
    esp_rom_delay_us(10);
    gpio_set_level(config_.trig_gpio, 0);

    const int64_t echo_high_timeout_at = esp_timer_get_time() + config_.echo_timeout_us;
    while (gpio_get_level(config_.echo_gpio) == 0)
    {
        if (esp_timer_get_time() > echo_high_timeout_at)
        {
            ESP_LOGW(SENSOR_TAG, "Echo start timeout");
            return false;
        }
        esp_rom_delay_us(1);
    }

    const int64_t pulse_start = esp_timer_get_time();
    const int64_t echo_low_timeout_at = pulse_start + config_.echo_timeout_us;
    while (gpio_get_level(config_.echo_gpio) == 1)
    {
        if (esp_timer_get_time() > echo_low_timeout_at)
        {
            ESP_LOGW(SENSOR_TAG, "Echo end timeout");
            return false;
        }
        esp_rom_delay_us(1);
    }
    const int64_t pulse_end = esp_timer_get_time();

    const int64_t pulse_us = pulse_end - pulse_start;
    *distance_cm = static_cast<int32_t>(pulse_us / 58);

    return true;
}
