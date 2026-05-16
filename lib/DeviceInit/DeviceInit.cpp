#include "DeviceInit.h"

#include "driver/gpio.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "nvs_flash.h"

namespace
{
    static const char *APP_TAG = "SMART_TRASHCAN";
}

static esp_err_t init_onboard_led()
{
    gpio_config_t led_cfg = {};
    led_cfg.pin_bit_mask = 1ULL << GPIO_NUM_2;
    led_cfg.mode = GPIO_MODE_OUTPUT;
    led_cfg.pull_up_en = GPIO_PULLUP_DISABLE;
    led_cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
    led_cfg.intr_type = GPIO_INTR_DISABLE;

    ESP_ERROR_CHECK(gpio_config(&led_cfg));
    ESP_ERROR_CHECK(gpio_set_level(GPIO_NUM_2, 0));
    return ESP_OK;
}

static esp_err_t init_nvs_storage()
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }

    return ret;
}

esp_err_t DeviceInit::init() const
{
    esp_err_t ret = init_onboard_led();
    if (ret != ESP_OK)
    {
        ESP_LOGE(APP_TAG, "LED initialization failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ret = init_nvs_storage();
    if (ret != ESP_OK)
    {
        ESP_LOGE(APP_TAG, "NVS initialization failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ret = esp_netif_init();
    if (ret != ESP_OK)
    {
        ESP_LOGE(APP_TAG, "esp_netif_init failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ret = esp_event_loop_create_default();
    if (ret != ESP_OK)
    {
        ESP_LOGE(APP_TAG, "esp_event_loop_create_default failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGI(APP_TAG, "Device initialization complete");
    return ESP_OK;
}