#include "esp_log.h"
#include "esp_err.h"
#include <multi_channel_relay.h>
#include "pins_arduino.h"

typedef struct LedState {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} LedState_t;

inline void sleepMs(int ms) { vTaskDelay(ms / portTICK_RATE_MS); }

void hardwareInitialise();
void setLedIntensity(const int newIntensity);
void setLedColour(const LedState_t &newLedColours);
void vDetectAndChangeFanSpeed(void *pvParameters);
int increaseFanSpeed();
int decreaseFanSpeed();
int getFanSpeed();


