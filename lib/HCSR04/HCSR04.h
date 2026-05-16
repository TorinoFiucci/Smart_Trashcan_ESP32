#pragma once

#include "driver/gpio.h"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

class HCSR04
{
public:
    struct Config
    {
        gpio_num_t trig_gpio = GPIO_NUM_17;
        gpio_num_t echo_gpio = GPIO_NUM_16;
        uint32_t trigger_pulse_us = 10;
        uint32_t echo_timeout_us = 25000;
        uint32_t sample_period_ms = 200;
        uint32_t task_stack_bytes = 4096;
        UBaseType_t task_priority = 5;
    };

    explicit HCSR04(const Config &config);

    esp_err_t init();
    esp_err_t start();

    bool getLatestDistance(int32_t *distance_cm, TickType_t timeout_ticks);

private:
    static void taskEntry(void *arg);
    void taskLoop();
    bool measureOnce(int32_t *distance_cm);

    Config config_;
    QueueHandle_t distance_queue_ = nullptr;
    TaskHandle_t task_handle_ = nullptr;
};
