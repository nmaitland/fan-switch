
#include "esp_log.h"

#include <multi_channel_relay.h>
#include "pins_arduino.h"

extern "C" {
    #include <button.h> 
}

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

    /* Begin Controlling Relay */
    button_event_t ev;
    QueueHandle_t button_events = button_init(PIN_BIT(G39));
    int fanLevel = 0;
    int lastFanLevel = -1;
    while (true) {
        
        if (fanLevel != lastFanLevel) {
            for (int i=0; i<4; i++) {
                relay.turn_off_channel(i);
            }

            switch(fanLevel) {
                case 1:
                ledColours.r = 0; ledColours.g = 5; ledColours.b = 0;
                break;
                case 2:
                ledColours.r = 5; ledColours.g = 5; ledColours.b = 0;
                break;
                case 3:
                ledColours.r = 5; ledColours.g = 0; ledColours.b = 0;
                break;
                case 0:
                default:
                ledColours.r = 0; ledColours.g = 5; ledColours.b = 5;
            }
            ws2812_write_leds(*newLedState);

            // pause to make sure there is no overlap
            sleepMs(500);

            if (fanLevel > 0) {
                relay.turn_on_channel(fanLevel);
            }

            lastFanLevel = fanLevel;
        }

        if (xQueueReceive(button_events, &ev, 1000/portTICK_PERIOD_MS)) {
            if ((ev.pin == G39) && (ev.event == BUTTON_DOWN)) {
                fanLevel++;
                if (fanLevel > 3) {
                    fanLevel = 0;
                }
            }
        }
    }
}

