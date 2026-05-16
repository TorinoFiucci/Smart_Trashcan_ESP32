#pragma once

#include "esp_err.h"
#include "esp_event.h"
#include "freertos/event_groups.h"
#include "mqtt_client.h"

class HCSR04;

class MqttManager
{
public:
    esp_err_t init();
    esp_err_t startPublishTask(HCSR04 *sensor);
    bool isConnected() const;

private:
    static void mqttEventHandler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data);
    static void publishTaskEntry(void *arg);

    void publishTask(HCSR04 *sensor);

    esp_mqtt_client_handle_t client_ = nullptr;
    EventGroupHandle_t event_group_ = nullptr;
    HCSR04 *sensor_ = nullptr;
};