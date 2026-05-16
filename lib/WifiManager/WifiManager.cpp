#include "WifiManager.h"

#include <cstring>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/event_groups.h"

namespace
{
    static const char *APP_TAG = "SMART_TRASHCAN";
    static constexpr EventBits_t WIFI_CONNECTED_BIT = BIT0;
}

esp_err_t WifiManager::init(const char *ssid, const char *password)
{
    ssid_ = ssid;
    password_ = password;

    if (event_group_ == nullptr)
    {
        event_group_ = xEventGroupCreate();
        if (event_group_ == nullptr)
        {
            ESP_LOGE(APP_TAG, "Failed to create Wi-Fi event group");
            return ESP_ERR_NO_MEM;
        }
    }

    esp_netif_t *sta_netif = esp_netif_create_default_wifi_sta();
    if (sta_netif == nullptr)
    {
        ESP_LOGE(APP_TAG, "Failed to create default Wi-Fi STA netif");
        return ESP_FAIL;
    }

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_err_t ret = esp_wifi_init(&cfg);
    if (ret != ESP_OK)
    {
        ESP_LOGE(APP_TAG, "esp_wifi_init failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ret = esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &WifiManager::wifiEventHandler, this, &wifi_event_handler_instance_);
    if (ret != ESP_OK)
    {
        ESP_LOGE(APP_TAG, "Wi-Fi event handler registration failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ret = esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &WifiManager::ipEventHandler, this, &ip_event_handler_instance_);
    if (ret != ESP_OK)
    {
        ESP_LOGE(APP_TAG, "IP event handler registration failed: %s", esp_err_to_name(ret));
        return ret;
    }

    wifi_config_t wifi_config = {};
    std::strncpy(reinterpret_cast<char *>(wifi_config.sta.ssid), ssid_, sizeof(wifi_config.sta.ssid));
    std::strncpy(reinterpret_cast<char *>(wifi_config.sta.password), password_, sizeof(wifi_config.sta.password));
    wifi_config.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    wifi_config.sta.pmf_cfg.capable = true;
    wifi_config.sta.pmf_cfg.required = false;

    ret = esp_wifi_set_mode(WIFI_MODE_STA);
    if (ret != ESP_OK)
    {
        ESP_LOGE(APP_TAG, "esp_wifi_set_mode failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ret = esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
    if (ret != ESP_OK)
    {
        ESP_LOGE(APP_TAG, "esp_wifi_set_config failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ret = esp_wifi_set_ps(WIFI_PS_NONE);
    if (ret != ESP_OK)
    {
        ESP_LOGE(APP_TAG, "esp_wifi_set_ps failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ret = esp_wifi_start();
    if (ret != ESP_OK)
    {
        ESP_LOGE(APP_TAG, "esp_wifi_start failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGI(APP_TAG, "Wi-Fi station initialization complete");
    return ESP_OK;
}

bool WifiManager::isConnected() const
{
    if (event_group_ == nullptr)
    {
        return false;
    }

    return (xEventGroupGetBits(event_group_) & WIFI_CONNECTED_BIT) != 0;
}

void WifiManager::waitForConnection() const
{
    if (event_group_ != nullptr)
    {
        xEventGroupWaitBits(event_group_, WIFI_CONNECTED_BIT, pdFALSE, pdTRUE, portMAX_DELAY);
    }
}

void WifiManager::wifiEventHandler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    auto *self = static_cast<WifiManager *>(arg);
    (void)event_data;

    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START)
    {
        ESP_LOGI(APP_TAG, "Wi-Fi started, connecting to %s", self->ssid_);
        esp_err_t ret = esp_wifi_connect();
        if (ret != ESP_OK)
        {
            ESP_LOGE(APP_TAG, "esp_wifi_connect failed: %s", esp_err_to_name(ret));
        }
        return;
    }

    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED)
    {
        ESP_LOGW(APP_TAG, "Wi-Fi disconnected, retrying connection");
        if (self->event_group_ != nullptr)
        {
            xEventGroupClearBits(self->event_group_, WIFI_CONNECTED_BIT);
        }
        esp_err_t ret = esp_wifi_connect();
        if (ret != ESP_OK)
        {
            ESP_LOGE(APP_TAG, "esp_wifi_connect failed: %s", esp_err_to_name(ret));
        }
        return;
    }
}

void WifiManager::ipEventHandler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    auto *self = static_cast<WifiManager *>(arg);

    if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP)
    {
        auto *event = static_cast<ip_event_got_ip_t *>(event_data);
        ESP_LOGI(APP_TAG, "Wi-Fi connected, IP: " IPSTR, IP2STR(&event->ip_info.ip));
        if (self->event_group_ != nullptr)
        {
            xEventGroupSetBits(self->event_group_, WIFI_CONNECTED_BIT);
        }
    }
}