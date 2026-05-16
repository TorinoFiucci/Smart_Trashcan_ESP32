#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "DeviceInit.h"
#include "HCSR04.h"
#include "MqttManager.h"
#include "WifiManager.h"

static constexpr const char *WIFI_SSID_VALUE = WIFI_SSID;
static constexpr const char *WIFI_PASS_VALUE = WIFI_PASS;

static const char *APP_TAG = "SMART_TRASHCAN";

extern "C" void app_main()
{
    DeviceInit device_init;
    ESP_ERROR_CHECK(device_init.init());

    HCSR04::Config sensor_cfg;
    sensor_cfg.trig_gpio = GPIO_NUM_17;
    sensor_cfg.echo_gpio = GPIO_NUM_16;
    sensor_cfg.sample_period_ms = 500;

    HCSR04 sensor(sensor_cfg);
    if (sensor.init() != ESP_OK)
    {
        ESP_LOGE(APP_TAG, "HCSR04 init failed");
        return;
    }
    if (sensor.start() != ESP_OK)
    {
        ESP_LOGE(APP_TAG, "HCSR04 task start failed");
        return;
    }

    WifiManager wifi_manager;
    ESP_ERROR_CHECK(wifi_manager.init(WIFI_SSID_VALUE, WIFI_PASS_VALUE));
    wifi_manager.waitForConnection();

    MqttManager mqtt_manager;
    ESP_ERROR_CHECK(mqtt_manager.init());
    ESP_ERROR_CHECK(mqtt_manager.startPublishTask(&sensor));

    while (true)
    {
        int32_t distance_cm = 0;
        if (sensor.getLatestDistance(&distance_cm, 0))
        {
            ESP_LOGI(APP_TAG, "Distance: %ld cm", static_cast<long>(distance_cm));
        }
        else
        {
            ESP_LOGW(APP_TAG, "No distance sample yet");
        }

        vTaskDelay(pdMS_TO_TICKS(500));
    }
}
