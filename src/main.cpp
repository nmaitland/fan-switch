
#include "esp_log.h"
#include "esp_err.h"
#include "nvs_flash.h"
#include "lwip/apps/netbiosns.h"

#include "pins_arduino.h"
#include "rest_server.h"
#include "hardware.h"

extern "C" {
    #include <button.h> 
    #include "wifi.h"
}

#define CONFIG_WS2812_NUM_LEDS 1
#define WS2812_LED_RMT_TX_CHANNEL 0
#define WS2812_LED_RMT_TX_GPIO 27
extern "C" {
    #include <ws2812_control.h>
}

const char* TAG = "relay_demo";

// Task to constantly change led brightnesses
static void vWobbleLeds(void *pvParameters)
{
    static int maxIntensity = 40;
    static int minIntensity = 5;
    static bool increasing = true;
    static int ledIntensity = 5;

    while (true) {
        sleepMs((50 * maxIntensity) / ledIntensity);
        if (increasing) {
            ledIntensity++;
            if (ledIntensity > maxIntensity) {
                increasing = false;
                ledIntensity--;
            }
        }
        else {
            ledIntensity--;
            if (ledIntensity < minIntensity) {
                increasing = true;
                ledIntensity++;
            }
            
        }
        setLedIntensity(ledIntensity);
    }        
}

void initWifi() {
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
      ESP_ERROR_CHECK(nvs_flash_erase());
      ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    esp_err_t err = wifi_network_up();
    if (err != ESP_OK) {
        ESP_LOGE(__func__, "Could not bring up network");
    }
    ESP_LOGE(__func__, "Done.");
}

extern "C" void app_main() {

    esp_log_level_set("wifi", ESP_LOG_WARN);
    esp_log_level_set("gpio", ESP_LOG_WARN);
    esp_log_level_set("wifi_config", ESP_LOG_DEBUG);
    esp_log_level_set(TAG, ESP_LOG_INFO);

    hardwareInitialise();

    // initialise the button event queue - note static as used by the task
    static QueueHandle_t buttonEventQueue = button_init(PIN_BIT(G39));
    configASSERT(buttonEventQueue);

    // create fan control tasks
    TaskHandle_t xHandle = NULL;
    xTaskCreate(vDetectAndChangeFanSpeed, "FanSpeedControl", 4096, &buttonEventQueue, tskIDLE_PRIORITY, &xHandle);
    configASSERT(xHandle);

    // create led brightness tasks
    xTaskCreate(vWobbleLeds, "WobbleLeds", 4096, NULL, tskIDLE_PRIORITY, &xHandle);
    configASSERT(xHandle);

    initWifi();

    ESP_ERROR_CHECK(initialise_mdns());
    netbiosns_init();
    netbiosns_set_name(CONFIG_EXAMPLE_MDNS_HOST_NAME);
    ESP_ERROR_CHECK(start_rest_server());
}

