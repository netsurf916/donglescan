#pragma once

#include <stdint.h>

#include "esp_err.h"

/* The on-board APA102-2020 RGB LED on the T-Dongle-C5. */
#define RGB_LED_CLOCK_PIN 4
#define RGB_LED_DATA_PIN  5

esp_err_t rgb_led_init(void);
esp_err_t rgb_led_set(uint8_t red, uint8_t green, uint8_t blue);
esp_err_t rgb_led_off(void);
