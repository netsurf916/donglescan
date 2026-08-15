#include <stdbool.h>

#include "driver/gpio.h"
#include "esp_err.h"

#include "t_dongle_rgb_led.h"

static bool rgb_led_initialized;

/*
 * Match the software GPIO transfer used by the Pololu APA102 Arduino library
 * used by LILYGO's T-Dongle-C5 example: data is set MSB-first, then sampled
 * by the LED on the rising clock edge, and each bit finishes with clock low.
 */
static void rgb_led_transfer(uint8_t value)
{
    for (uint8_t mask = 0x80; mask != 0; mask >>= 1) {
        gpio_set_level(RGB_LED_DATA_PIN, (value & mask) != 0);
        gpio_set_level(RGB_LED_CLOCK_PIN, 1);
        gpio_set_level(RGB_LED_CLOCK_PIN, 0);
    }
}

static void rgb_led_start_frame(void)
{
    rgb_led_transfer(0x00);
    rgb_led_transfer(0x00);
    rgb_led_transfer(0x00);
    rgb_led_transfer(0x00);
}

static void rgb_led_send_color(uint8_t red, uint8_t green, uint8_t blue,
                               uint8_t brightness)
{
    brightness &= 0x1F;

    rgb_led_transfer(0xE0 | brightness);
    rgb_led_transfer(blue);
    rgb_led_transfer(green);
    rgb_led_transfer(red);
}

static void rgb_led_end_frame(void)
{
    /*
     * Pololu's endFrame(count) sends (count + 14) / 16 zero bytes.  There is
     * one APA102 on the T-Dongle C5, so exactly one zero byte is required.
     */
    rgb_led_transfer(0x00);

    /* Leave both lines low, as Pololu's init()/endFrame() implementation does. */
    gpio_set_level(RGB_LED_DATA_PIN, 0);
    gpio_set_level(RGB_LED_CLOCK_PIN, 0);
}

static void rgb_led_write_frame(uint8_t red, uint8_t green, uint8_t blue)
{
    rgb_led_start_frame();
    rgb_led_send_color(red, green, blue, 31);
    rgb_led_end_frame();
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

    gpio_set_level(RGB_LED_DATA_PIN, 0);
    gpio_set_level(RGB_LED_CLOCK_PIN, 0);
    rgb_led_initialized = true;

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
