
#include "esp_log.h"

#include <multi_channel_relay.h>
#include "pins_arduino.h"


static const char* TAG = "camera_demo";

Multi_Channel_Relay relay;


extern "C" void app_main() {

    esp_log_level_set("wifi", ESP_LOG_WARN);
    esp_log_level_set("gpio", ESP_LOG_WARN);
    esp_log_level_set(TAG, ESP_LOG_INFO);


    // Set I2C address and start relay
    relay.begin(0x11, (gpio_num_t)SDA, (gpio_num_t)SCL);

    relay.scanI2CDevice();

// while(1) {
    /* Begin Controlling Relay */
    ESP_LOGI(TAG, "Channel 1 on");
    relay.turn_on_channel(1);
    ets_delay_us(500000);
    ESP_LOGI(TAG, "Channel 2 on");
    relay.turn_off_channel(1);
    relay.turn_on_channel(2);
    ets_delay_us(500000);
    ESP_LOGI(TAG, "Channel 3 on");
    relay.turn_off_channel(2);
    relay.turn_on_channel(3);
    ets_delay_us(500000);
    ESP_LOGI(TAG, "Channel 4 on");
    relay.turn_off_channel(3);
    relay.turn_on_channel(4);
    ets_delay_us(500000);
    relay.turn_off_channel(4);

    relay.channelCtrl(CHANNEL1_BIT |
                      CHANNEL2_BIT |
                      CHANNEL3_BIT |
                      CHANNEL4_BIT);
    ESP_LOGI(TAG, "Turn all channels on, State: %02x", relay.getChannelState());

    ets_delay_us(2000000);

    relay.channelCtrl(CHANNEL1_BIT |
                      CHANNEL3_BIT);
    ESP_LOGI(TAG, "Turn 1 3 channels on, State: %02x", relay.getChannelState());

    ets_delay_us(2000000);

    relay.channelCtrl(CHANNEL2_BIT |
                      CHANNEL4_BIT);
    ESP_LOGI(TAG, "Turn 2 4 channels on, State: %02x", relay.getChannelState());

    ets_delay_us(2000000);


    relay.channelCtrl(0);
    ESP_LOGI(TAG, "Turn off all channels, State: %02x", relay.getChannelState());

    ets_delay_us(2000000);
// }
    while(1);
}

