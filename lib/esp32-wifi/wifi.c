#include <sys/types.h>
#include <sys/socket.h>
#include <string.h>
#include <stdlib.h>

#include "freertos/event_groups.h"

#include "esp_wifi.h"
#include "esp_log.h"
#include "esp_err.h"
#include "esp_event.h"
#include "esp_netif.h"

#include "sdkconfig.h"
#include "wifi.h"

static const char* TAG = "wifi_config";

const int SCAN_BIT = BIT0;
const int STRT_BIT = BIT1;
const int DISC_BIT = BIT2;
const int DHCP_BIT = BIT3;

typedef struct known_ap {
    uint8_t* ssid;
    uint8_t* password;
} known_ap_t;

struct known_ap known_aps[] = {
      {.ssid = (uint8_t*)CONFIG_WIFI_AP1_SSID, .password = (uint8_t*)CONFIG_WIFI_AP1_PASSWORD}
    , {.ssid = (uint8_t*)CONFIG_WIFI_AP2_SSID, .password = (uint8_t*)CONFIG_WIFI_AP2_PASSWORD}
    , {.ssid = (uint8_t*)CONFIG_WIFI_AP3_SSID, .password = (uint8_t*)CONFIG_WIFI_AP3_PASSWORD}
};

static void event_handler(void* ctx, esp_event_base_t event_base, int32_t event_id, void* event_data)
{
    EventGroupHandle_t xWifiEventGroup = (EventGroupHandle_t)ctx;

    if (event_base == WIFI_EVENT) {
        switch(event_id) {
        case WIFI_EVENT_STA_START:
            ESP_LOGI(TAG, "started");
            xEventGroupSetBits(xWifiEventGroup, STRT_BIT);
            break;
        case WIFI_EVENT_SCAN_DONE:
            ESP_LOGI(TAG, "Scan done");
            xEventGroupSetBits(xWifiEventGroup, SCAN_BIT);
            break;
        case WIFI_EVENT_STA_CONNECTED:
            ESP_LOGI(TAG, "connected");
            break;
        case WIFI_EVENT_STA_DISCONNECTED:
            ESP_LOGI(TAG, "disconnected");
            xEventGroupSetBits(xWifiEventGroup, DISC_BIT);
            break;
        case WIFI_EVENT_STA_STOP:
            ESP_LOGI(TAG, "stopped");
            break;
        default:
            ESP_LOGW(TAG, "Unhandled wifi event (%d)", event_id);
            break;
        }
    }
    else if (event_base == IP_EVENT) {
        switch(event_id) {
        case IP_EVENT_STA_GOT_IP:
            ESP_LOGI(TAG, "dhcp");
            xEventGroupSetBits(xWifiEventGroup, DHCP_BIT);
            break;
        default:
            ESP_LOGW(TAG, "Unhandled ip event (%d)", event_id);
            break;
        }
    }
}

#ifdef MONITOR_WIFI
static void vMonitorWifi(void *pvParameters) {
    while(1) {
        wifi_ap_record_t ap;
        esp_err_t result = esp_wifi_sta_get_ap_info(&ap);
        switch (result) {
            case ESP_OK: 
                ESP_LOGI(TAG, "Connected - AP: %s - RSSI: %d", ap.ssid, ap.rssi);
                if (ap.rssi < -90) {
                    ESP_LOGI(TAG, "Forcing disconnect!");
                    esp_wifi_disconnect();
                }
                break;
            case ESP_ERR_WIFI_CONN:
                ESP_LOGI(TAG, "Not initialised");
                break;
            case ESP_ERR_WIFI_NOT_CONNECT: 
                ESP_LOGI(TAG, "Disconnected");
                break;
        }
        vTaskDelay(2000 / portTICK_RATE_MS);
    }
}
#endif

static EventGroupHandle_t xWifiEventGroup = NULL;
static void vConnectWifiStateMachine(void *pvParameters) {
    uint16_t apCount;
    wifi_ap_record_t *list = NULL;
    int match, f;
    int i = 0;
    int j;
    int state = 0;
    int done = 0;

    wifi_config_t wifi_config = {
        .sta = {
            .threshold.authmode = WIFI_AUTH_WPA2_PSK,
            .pmf_cfg = {
                .capable = true,
                .required = false
            },
        },
    };

    wifi_scan_config_t scanConf =
        { .ssid = NULL, .bssid = NULL, .channel = 0, .show_hidden = true };

    while (!done) {
        switch (state) {
        case 0:
            while (!(xEventGroupWaitBits(xWifiEventGroup, STRT_BIT , pdFALSE, pdFALSE, portMAX_DELAY) & STRT_BIT));
            xEventGroupClearBits(xWifiEventGroup, SCAN_BIT);
            ESP_ERROR_CHECK(esp_wifi_scan_start(&scanConf, 0));
            while (!(xEventGroupWaitBits(xWifiEventGroup, SCAN_BIT , pdFALSE, pdFALSE, portMAX_DELAY) & SCAN_BIT));
            apCount = 0;
            esp_wifi_scan_get_ap_num(&apCount);
            if (!apCount) break;
            free(list);
            list = (wifi_ap_record_t *)malloc(sizeof(wifi_ap_record_t) * apCount);
            ESP_ERROR_CHECK(esp_wifi_scan_get_ap_records(&apCount, list));
            ESP_LOGI(TAG, "Found %d wifi networks:", apCount);
            for (i = 0; i < apCount; i++) {
                ESP_LOGI(TAG, "%d %s", list[i].rssi, (char *)list[i].ssid);
            }
            i = 0;
            /* falls through */
        case 1:
            state = 0;
            for (match = 0; i < apCount && !match; i++) {
                for (j = 0; j < CONFIG_WIFI_AP_COUNT && !match; j++) {
                    match = !strcasecmp((char *)list[i].ssid, (char *)known_aps[j].ssid);
                }
            }
            if (!match) break;
            state = 1;
            strncpy((char *)wifi_config.sta.ssid, (char *)list[i-1].ssid, 32);
            strncpy((char *)wifi_config.sta.password, (char *)known_aps[j-1].password, 64);
            ESP_LOGI(TAG, "Setting WiFi configuration SSID %s...", (char *)wifi_config.sta.ssid);
            esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
            xEventGroupClearBits(xWifiEventGroup, DISC_BIT | DHCP_BIT);
            esp_wifi_connect();
            ESP_LOGI(TAG, "Waiting for IP address...");
            state = 2;
            /* falls through */
        case 2:
            f = xEventGroupWaitBits(xWifiEventGroup, DHCP_BIT|DISC_BIT , pdFALSE, pdFALSE, portMAX_DELAY);
            if (f & DISC_BIT) { 
                state = 1; 
            } 
            else if (f & DHCP_BIT) {
                state = 3;
            }
            break;
        case 3:
            // wait for a disconnect
            f = xEventGroupWaitBits(xWifiEventGroup, DISC_BIT , pdFALSE, pdFALSE, portMAX_DELAY);
            if (f & DISC_BIT) { 
                state = 0; 
            } 
        }
    }
}

esp_err_t wifi_network_up()
{

    ESP_ERROR_CHECK(esp_netif_init());
    esp_netif_t *esp_netif = NULL;
    esp_netif = esp_netif_next(esp_netif);
    if (NULL != esp_netif) {
        ESP_ERROR_CHECK(esp_netif_set_hostname(esp_netif, "esp_fan"));
    }
    else {
        ESP_LOGE(TAG, "esp_netif is NULL!! Can't set hostname");
    }

    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    xWifiEventGroup = xEventGroupCreate();
    configASSERT(xWifiEventGroup);
    xEventGroupClearBits(xWifiEventGroup, STRT_BIT);

    esp_event_handler_instance_t instance_any_id;
    esp_event_handler_instance_t instance_got_ip;
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT,
                                                        ESP_EVENT_ANY_ID,
                                                        &event_handler,
                                                        xWifiEventGroup,
                                                        &instance_any_id));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT,
                                                        ESP_EVENT_ANY_ID,
                                                        &event_handler,
                                                        xWifiEventGroup,
                                                        &instance_got_ip));

    wifi_config_t wifi_config = {
        .sta = {
            .threshold.authmode = WIFI_AUTH_WPA2_PSK,
            .pmf_cfg = {
                .capable = true,
                .required = false
            },
        },
    };

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA) );
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config) );
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "Initialised wifi client");

    // create led brightness tasks
    TaskHandle_t xHandle = NULL;
    xTaskCreate(vConnectWifiStateMachine, "ConnectWifi", 4096, NULL, tskIDLE_PRIORITY, &xHandle);
    configASSERT(xHandle);

#ifdef MONITOR_WIFI
    xTaskCreate(vMonitorWifi, "MonitorWifi", 4096, NULL, tskIDLE_PRIORITY, &xHandle);
    configASSERT(xHandle);
#endif

    return ESP_OK;
}

