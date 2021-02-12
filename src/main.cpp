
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

const char* TAG = "relay_demo";

Multi_Channel_Relay relay;

struct LedBrightness {
    uint8_t b;
    uint8_t r;
    uint8_t g;
    uint8_t x;
} ;

struct LedState {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} ;

int currentIntensity = 5;
struct LedState currentLedState = { 0, 0, 0 };

static SemaphoreHandle_t xLedSemaphore = NULL;

static void setLeds(const struct LedState &newLedState, const int newIntensity) {

    if( xSemaphoreTake( xLedSemaphore, ( TickType_t ) 5 ) == pdTRUE )
    {
        static LedBrightness ledBrightness = { 0, 0, 0, 0 };
        ledBrightness.r = newLedState.r * newIntensity / 256;
        ledBrightness.b = newLedState.b * newIntensity / 256;
        ledBrightness.g = newLedState.g * newIntensity / 256;
        ws2812_write_leds(*((led_state*)&ledBrightness));
        xSemaphoreGive( xLedSemaphore );
    }
}

// Task to switch fan between levels
static void vDetectAndChangeFanSpeed(void *pvParameters)
{
    static button_event_t ev;
    static int fanLevel = 0;
    static int lastFanLevel = -1;
    static QueueHandle_t *buttonEventQueue = *((QueueHandle_t**)pvParameters);

    while (true) {
        
        if (fanLevel != lastFanLevel) {
            for (static int i=0; i<4; i++) {
                relay.turn_off_channel(i);
            }

            ESP_LOGI(TAG, "Current fan level: %d", fanLevel);
            switch(fanLevel) {
                case 1:
                currentLedState = { 128, 128, 0 };
                break;
                case 2:
                currentLedState = { 224, 64, 0 };
                break;
                case 3:
                currentLedState = { 255, 0, 0 };
                break;
                case 0:
                default:
                currentLedState = { 64, 128, 64 };
            }
            setLeds(currentLedState, currentIntensity);

            // pause to make sure there is no overlap
            sleepMs(500);

            if (fanLevel > 0) {
                relay.turn_on_channel(fanLevel);
            }

            lastFanLevel = fanLevel;
        }

        if (xQueueReceive(buttonEventQueue, &ev, 1000/portTICK_PERIOD_MS) == pdTRUE) {
            if ((ev.pin == G39) && (ev.event == BUTTON_DOWN)) {
                fanLevel++;
                if (fanLevel > 3) {
                    fanLevel = 0;
                }
            }
        }
    }
}

// Task to constantly change led brightnesses
static void vWobbleLeds(void *pvParameters)
{
    static int maxIntensity = 40;
    static int minIntensity = 5;
    static bool increasing = true;
    while (true) {
        sleepMs((50 * maxIntensity) / currentIntensity);
        if (increasing) {
            currentIntensity++;
            if (currentIntensity > maxIntensity) {
                increasing = false;
                currentIntensity--;
            }
        }
        else {
            currentIntensity--;
            if (currentIntensity < minIntensity) {
                increasing = true;
                currentIntensity++;
            }
            
        }
        setLeds(currentLedState, currentIntensity);
    }        
}

extern "C" void app_main() {

    esp_log_level_set("wifi", ESP_LOG_WARN);
    esp_log_level_set("gpio", ESP_LOG_WARN);
    esp_log_level_set(TAG, ESP_LOG_INFO);

    // Set I2C address and start relay
    relay.begin(0x11, (gpio_num_t)SDA, (gpio_num_t)SCL);
    relay.scanI2CDevice();

    // init led control
    ws2812_control_init();

    // create led protection semaphore
    xLedSemaphore = xSemaphoreCreateMutex();
    configASSERT(xLedSemaphore);


    // initialise the button event queue - note static as used by the task
    static QueueHandle_t buttonEventQueue = button_init(PIN_BIT(G39));

    // create fan control tasks
    TaskHandle_t xHandle = NULL;
    xTaskCreate(vDetectAndChangeFanSpeed, "FanSpeedControl", 4096, &buttonEventQueue, tskIDLE_PRIORITY, &xHandle);
    configASSERT(xHandle);

    // create led brightness tasks
    xTaskCreate(vWobbleLeds, "WobbleLeds", 4096, NULL, tskIDLE_PRIORITY, &xHandle);
    configASSERT(xHandle);

}

