
#include "esp_log.h"

#include <multi_channel_relay.h>
#include "pins_arduino.h"

#define CONFIG_WS2812_NUM_LEDS 1
#define WS2812_LED_RMT_TX_CHANNEL 0
#define WS2812_LED_RMT_TX_GPIO 27
extern "C" {
    #include <ws2812_control.h>
}

inline void sleepMs(int ms) { vTaskDelay(ms / portTICK_RATE_MS); }

static const char* TAG = "relay_demo";

Multi_Channel_Relay relay;

struct LedColours {
    uint8_t b;
    uint8_t r;
    uint8_t g;
    uint8_t x;
} ;

extern "C" void app_main() {

    esp_log_level_set("wifi", ESP_LOG_WARN);
    esp_log_level_set("gpio", ESP_LOG_WARN);
    esp_log_level_set(TAG, ESP_LOG_INFO);

    // Set I2C address and start relay
    relay.begin(0x11, (gpio_num_t)SDA, (gpio_num_t)SCL);

    relay.scanI2CDevice();

    ws2812_control_init();

    LedColours ledColours;
    struct led_state *newLedState = (led_state*)&ledColours;

    ledColours.x = 0;

    ESP_LOGI(TAG, "Red");
    ledColours.r = 255;
    ledColours.g = 0;
    ledColours.b = 0;
    ws2812_write_leds(*newLedState);
    sleepMs(5000);

    ESP_LOGI(TAG, "Green");
    ledColours.r = 0;
    ledColours.g = 255;
    ledColours.b = 0;
    ws2812_write_leds(*newLedState);
    sleepMs(5000);

    ESP_LOGI(TAG, "Blue");
    ledColours.r = 0;
    ledColours.g = 0;
    ledColours.b = 255;
    ws2812_write_leds(*newLedState);
    sleepMs(5000);

    ESP_LOGI(TAG, "All");
    ledColours.r = 255;
    ledColours.g = 255;
    ledColours.b = 255;
    ws2812_write_leds(*newLedState);
    sleepMs(5000);

    ESP_LOGI(TAG, "None");
    ledColours.r = 0;
    ledColours.g = 0;
    ledColours.b = 0;
    ws2812_write_leds(*newLedState);
    sleepMs(5000);

    /* Begin Controlling Relay */
    ESP_LOGI(TAG, "Channel 1 on");
    relay.turn_on_channel(1);
    sleepMs(500);
    ESP_LOGI(TAG, "Channel 2 on");
    relay.turn_off_channel(1);
    relay.turn_on_channel(2);
    sleepMs(500);
    ESP_LOGI(TAG, "Channel 3 on");
    relay.turn_off_channel(2);
    relay.turn_on_channel(3);
    sleepMs(500);
    ESP_LOGI(TAG, "Channel 4 on");
    relay.turn_off_channel(3);
    relay.turn_on_channel(4);
    sleepMs(500);
    relay.turn_off_channel(4);

    relay.channelCtrl(CHANNEL1_BIT |
                      CHANNEL2_BIT |
                      CHANNEL3_BIT |
                      CHANNEL4_BIT);
    ESP_LOGI(TAG, "Turn all channels on, State: %02x", relay.getChannelState());

    sleepMs(2000);

    relay.channelCtrl(CHANNEL1_BIT |
                      CHANNEL3_BIT);
    ESP_LOGI(TAG, "Turn 1 3 channels on, State: %02x", relay.getChannelState());

    sleepMs(2000);

    relay.channelCtrl(CHANNEL2_BIT |
                      CHANNEL4_BIT);
    ESP_LOGI(TAG, "Turn 2 4 channels on, State: %02x", relay.getChannelState());

    sleepMs(2000);


    relay.channelCtrl(0);
    ESP_LOGI(TAG, "Turn off all channels, State: %02x", relay.getChannelState());

    sleepMs(2000);
    
}

