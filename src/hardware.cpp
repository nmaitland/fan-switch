
#include "esp_log.h"
#include "esp_err.h"
#include <multi_channel_relay.h>
#include "pins_arduino.h"
#include "hardware.h"
extern "C" {
    #include <button.h> 
    #include <ws2812_control.h>
}

static const char* TAG = "hardware";
static const int RELAY_DISCONNECT_DELAY_MS = 250;

// must be semaphore protected!
static int currentFanSpeed = 0;
static SemaphoreHandle_t xFanSemaphore = NULL;

static SemaphoreHandle_t xLedSemaphore = NULL;

Multi_Channel_Relay relay;

void hardwareInitialise() {
    // Set I2C address and start relay
    ESP_LOGI(TAG, "Initialising Relays");
    relay.begin(0x11, (gpio_num_t)SDA, (gpio_num_t)SCL);
    relay.scanI2CDevice();

    // create protection semaphores
    xLedSemaphore = xSemaphoreCreateMutex();
    configASSERT(xLedSemaphore);
    xFanSemaphore = xSemaphoreCreateMutex();
    configASSERT(xFanSemaphore);

    currentFanSpeed = 0;

    // init led control
    ESP_LOGI(TAG, "Initialising LED");
    ws2812_control_init();

    ESP_LOGI(TAG, "Initialising fan speed to zero");
    decreaseFanSpeed();
}

typedef struct LedBrightness {
    uint8_t b;
    uint8_t r;
    uint8_t g;
    uint8_t x;
} LedBrightness_t;

static LedState_t currentLedColours = { 0, 0, 0 };
static int currentIntensity = 0;
static LedBrightness_t ledHwValues = { 0, 0, 0, 0 };

void setLedIntensity(const int newIntensity) {

    if( xSemaphoreTake( xLedSemaphore, ( TickType_t ) 5 ) == pdTRUE )
    {
        ledHwValues.r = currentLedColours.r * newIntensity / 256;
        ledHwValues.b = currentLedColours.b * newIntensity / 256;
        ledHwValues.g = currentLedColours.g * newIntensity / 256;
        ESP_LOGD(TAG, "Intensity: Writing LEDs %d, %d, %d", ledHwValues.r, ledHwValues.g, ledHwValues.b);
        ws2812_write_leds(*((led_state*)&ledHwValues));
        currentIntensity = newIntensity;
        xSemaphoreGive( xLedSemaphore );
    }
}

void setLedColour(const LedState_t &newLedColours) {

    if( xSemaphoreTake( xLedSemaphore, ( TickType_t ) 5 ) == pdTRUE )
    {
        ledHwValues.r = newLedColours.r * currentIntensity / 256;
        ledHwValues.b = newLedColours.b * currentIntensity / 256;
        ledHwValues.g = newLedColours.g * currentIntensity / 256;
        ESP_LOGD(TAG, "Colour: writing LEDs %d, %d, %d", ledHwValues.r, ledHwValues.g, ledHwValues.b);
        ws2812_write_leds(*((led_state*)&ledHwValues));
        currentLedColours = newLedColours;
        xSemaphoreGive( xLedSemaphore );
    }
}

// Task to switch fan between levels
int changeFanSpeed(int fanSpeed)
{
    if (fanSpeed != currentFanSpeed) {
        for (int i=0; i<4; i++) {
            esp_err_t result = relay.turn_off_channel(i);
            ESP_LOGD(TAG, "Turning off relay %d result: %d", i, result);
        }

        ESP_LOGD(TAG, "New fan level: %d", fanSpeed);
        LedState_t newLedColours;
        switch(fanSpeed) {
            case 1:
            newLedColours = { 128, 128, 0 };
            break;
            case 2:
            newLedColours = { 224, 64, 0 };
            break;
            case 3:
            newLedColours = { 255, 0, 0 };
            break;
            case 0:
            default:
            newLedColours = { 64, 128, 64 };
        }
        setLedColour(newLedColours);

        // pause to make sure there is no overlap
        sleepMs(RELAY_DISCONNECT_DELAY_MS);

        if (fanSpeed > 0) {
            esp_err_t result = relay.turn_on_channel(fanSpeed);
            ESP_LOGD(TAG, "Turning off relay %d result: %d", fanSpeed, result);

        }

        currentFanSpeed = fanSpeed;
    }
    return fanSpeed;
}

// Task to switch fan between levels on buttion press
void vDetectAndChangeFanSpeed(void *pvParameters)
{
    static button_event_t ev;
    static QueueHandle_t *buttonEventQueue = *((QueueHandle_t**)pvParameters);

    while (true) {
        if (xQueueReceive(buttonEventQueue, &ev, 1000/portTICK_PERIOD_MS) == pdTRUE) {
            if ((ev.pin == G39) && (ev.event == BUTTON_DOWN)) {
                increaseFanSpeed();
            }
        }
    }
}

int increaseFanSpeed() {
    int fanSpeed = -1;
    if( xSemaphoreTake( xFanSemaphore, ( TickType_t ) 1000 ) == pdTRUE ) {
        fanSpeed = currentFanSpeed+1;
        if (fanSpeed > 3) {
            fanSpeed = 0;
        }
        changeFanSpeed(fanSpeed);
        xSemaphoreGive(xFanSemaphore);
    }
    return fanSpeed;
}

int decreaseFanSpeed() {
    int fanSpeed = -1;
    if( xSemaphoreTake( xFanSemaphore, ( TickType_t ) 1000 ) == pdTRUE ) {
        fanSpeed = currentFanSpeed-1;
        if (fanSpeed < 0) {
            fanSpeed = 0;
        }
        changeFanSpeed(fanSpeed);
        xSemaphoreGive(xFanSemaphore);
    }
    return fanSpeed;
}

int getFanSpeed() {
    int fanSpeed = -1;
    if( xSemaphoreTake( xFanSemaphore, ( TickType_t ) 1000 ) == pdTRUE ) {
        fanSpeed = currentFanSpeed;
        xSemaphoreGive(xFanSemaphore);
    }
    return fanSpeed;
}

