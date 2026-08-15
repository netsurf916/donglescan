#include <stdbool.h>

#include "driver/gpio.h"
#include "esp_err.h"

#include "t_dongle_rgb_led.h"

static bool rgb_led_initialized;

static void rgb_led_write_byte(uint8_t value)
{
    /* APA102 data is sampled on the rising clock edge, MSB first. */
    for (uint8_t mask = 0x80; mask != 0; mask >>= 1) {
        gpio_set_level(RGB_LED_CLOCK_PIN, 0);
        gpio_set_level(RGB_LED_DATA_PIN, (value & mask) != 0);
        gpio_set_level(RGB_LED_CLOCK_PIN, 1);
    }
}

static void rgb_led_write_frame(uint8_t red, uint8_t green, uint8_t blue)
{
    /* Start frame, one LED frame (BGR), and enough end clocks to latch it. */
    for (int i = 0; i < 4; i++) {
        rgb_led_write_byte(0x00);
    }

    rgb_led_write_byte(0xFF); /* Header plus maximum global brightness. */
    rgb_led_write_byte(blue);
    rgb_led_write_byte(green);
    rgb_led_write_byte(red);

    for (int i = 0; i < 4; i++) {
        rgb_led_write_byte(0xFF);
    }

    gpio_set_level(RGB_LED_CLOCK_PIN, 0);
    gpio_set_level(RGB_LED_DATA_PIN, 0);
}

esp_err_t rgb_led_init(void)
{
    const gpio_config_t gpio_cfg = {
        .pin_bit_mask = (1ULL << RGB_LED_CLOCK_PIN) |
                        (1ULL << RGB_LED_DATA_PIN),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };

    esp_err_t err = gpio_config(&gpio_cfg);
    if (err != ESP_OK) {
        return err;
    }

    rgb_led_initialized = true;

    /* Do not inherit an indeterminate LED state across a reset. */
    return rgb_led_off();
}

esp_err_t rgb_led_set(uint8_t red, uint8_t green, uint8_t blue)
{
    if (!rgb_led_initialized) {
        return ESP_ERR_INVALID_STATE;
    }

    rgb_led_write_frame(red, green, blue);
    return ESP_OK;
}

esp_err_t rgb_led_off(void)
{
    return rgb_led_set(0, 0, 0);
}
