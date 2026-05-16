#pragma once

#include "esp_err.h"
#include "esp_event.h"
#include "freertos/event_groups.h"

class WifiManager
{
public:
    esp_err_t init(const char *ssid, const char *password);
    bool isConnected() const;
    void waitForConnection() const;

private:
    static void wifiEventHandler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data);
    static void ipEventHandler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data);

    const char *ssid_ = nullptr;
    const char *password_ = nullptr;
    EventGroupHandle_t event_group_ = nullptr;
    esp_event_handler_instance_t wifi_event_handler_instance_ = nullptr;
    esp_event_handler_instance_t ip_event_handler_instance_ = nullptr;
};