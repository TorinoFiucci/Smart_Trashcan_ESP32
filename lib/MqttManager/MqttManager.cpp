#include "MqttManager.h"

#include <cstdio>

#include "HCSR04.h"
#include "esp_event.h"
#include "esp_log.h"
#include "freertos/event_groups.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace
{
    static const char *APP_TAG = "SMART_TRASHCAN";
    static constexpr EventBits_t MQTT_CONNECTED_BIT = BIT1;
    static constexpr uint32_t MQTT_PUBLISH_INTERVAL_MS = 10000;
    static constexpr const char *MQTT_BROKER_URI = "mqtt://192.168.0.164:1883";
    static constexpr const char *MQTT_DISTANCE_TOPIC = "trashcan/public/01/distance";
}

esp_err_t MqttManager::init()
{
    if (event_group_ == nullptr)
    {
        event_group_ = xEventGroupCreate();
        if (event_group_ == nullptr)
        {
            ESP_LOGE(APP_TAG, "Failed to create MQTT event group");
            return ESP_ERR_NO_MEM;
        }
    }

    esp_mqtt_client_config_t mqtt_cfg = {};
    mqtt_cfg.broker.address.uri = MQTT_BROKER_URI;
    mqtt_cfg.session.protocol_ver = MQTT_PROTOCOL_V_5;

    client_ = esp_mqtt_client_init(&mqtt_cfg);
    if (client_ == nullptr)
    {
        ESP_LOGE(APP_TAG, "Failed to initialize MQTT client");
        return ESP_FAIL;
    }

    esp_err_t ret = esp_mqtt_client_register_event(client_, MQTT_EVENT_ANY, &MqttManager::mqttEventHandler, this);
    if (ret != ESP_OK)
    {
        ESP_LOGE(APP_TAG, "MQTT event handler registration failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ret = esp_mqtt_client_start(client_);
    if (ret != ESP_OK)
    {
        ESP_LOGE(APP_TAG, "esp_mqtt_client_start failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGI(APP_TAG, "MQTT client started");
    return ESP_OK;
}

esp_err_t MqttManager::startPublishTask(HCSR04 *sensor)
{
    if (sensor == nullptr)
    {
        return ESP_ERR_INVALID_ARG;
    }

    sensor_ = sensor;
    BaseType_t result = xTaskCreate(&MqttManager::publishTaskEntry, "mqtt_publish_task", 4096, this, 5, nullptr);
    if (result != pdPASS)
    {
        ESP_LOGE(APP_TAG, "Failed to create MQTT publish task");
        return ESP_FAIL;
    }
    return ESP_OK;
}

bool MqttManager::isConnected() const
{
    if (event_group_ == nullptr)
    {
        return false;
    }

    return (xEventGroupGetBits(event_group_) & MQTT_CONNECTED_BIT) != 0;
}

void MqttManager::mqttEventHandler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    (void)event_base;
    auto *self = static_cast<MqttManager *>(arg);
    auto *event = static_cast<esp_mqtt_event_handle_t>(event_data);

    switch (event_id)
    {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(APP_TAG, "MQTT connected to %s", MQTT_BROKER_URI);
        if (self->event_group_ != nullptr)
        {
            xEventGroupSetBits(self->event_group_, MQTT_CONNECTED_BIT);
        }
        break;

    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGW(APP_TAG, "MQTT disconnected");
        if (self->event_group_ != nullptr)
        {
            xEventGroupClearBits(self->event_group_, MQTT_CONNECTED_BIT);
        }
        break;

    case MQTT_EVENT_ERROR:
        if (event->error_handle != nullptr)
        {
            ESP_LOGE(APP_TAG, "MQTT error type=%d", event->error_handle->error_type);
        }
        else
        {
            ESP_LOGE(APP_TAG, "MQTT error event");
        }
        break;

    default:
        break;
    }
}

void MqttManager::publishTaskEntry(void *arg)
{
    auto *self = static_cast<MqttManager *>(arg);
    self->publishTask(self->sensor_);
}

void MqttManager::publishTask(HCSR04 *sensor)
{
    const TickType_t publish_delay = pdMS_TO_TICKS(MQTT_PUBLISH_INTERVAL_MS);

    while (true)
    {
        int32_t distance_cm = 0;
        if (sensor != nullptr && sensor->getLatestDistance(&distance_cm, 0))
        {
            if (isConnected() && client_ != nullptr)
            {
                char payload[16];
                std::snprintf(payload, sizeof(payload), "%ld", static_cast<long>(distance_cm));
                const int message_id = esp_mqtt_client_publish(client_, MQTT_DISTANCE_TOPIC, payload, 0, 1, 0);
                if (message_id >= 0)
                {
                    ESP_LOGI(APP_TAG, "Published distance %s cm to %s (msg_id=%d)", payload, MQTT_DISTANCE_TOPIC, message_id);
                }
                else
                {
                    ESP_LOGW(APP_TAG, "MQTT publish failed");
                }
            }
            else
            {
                ESP_LOGW(APP_TAG, "MQTT not connected, skipping publish");
            }
        }
        else
        {
            ESP_LOGW(APP_TAG, "No distance sample available for publish");
        }

        vTaskDelay(publish_delay);
    }
}