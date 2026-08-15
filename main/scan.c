#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "esp_wifi.h"
#include "esp_log.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "regex.h"
#include "t_dongle_lcd.h"
#include "esp_random.h"

#include <stdio.h>
#include <string.h>

// Logging tag
const char *TAG = "scan";

// WiFi scanning parameters
#define WIFI_FIRST_CHANNEL       1
#define WIFI_LAST_CHANNEL        13
#define WIFI_CHANNEL_COUNT       (WIFI_LAST_CHANNEL - WIFI_FIRST_CHANNEL + 1)
#define WIFI_OBSERVATION_MS      400

// 5ghz channel list
/*
static const uint8_t wifi_5g_channels[] = {
    36, 40, 44, 48,
    52, 56, 60, 64,
    100, 104, 108, 112,
    116, 120, 124, 128,
    132, 136, 140, 144,
    149, 153, 157, 161, 165
};
#define WIFI_5G_CHANNEL_COUNT (sizeof(wifi_5g_channels) / sizeof(wifi_5g_channels[0]))
*/

// WiFi scanning functions
static void wifi_init(void);
static uint16_t wifi_scan_5g_ch(uint8_t channel, uint32_t observation_ms);
static uint16_t wifi_scan_2g_ch(uint8_t channel, uint32_t observation_ms);
static uint16_t wifi_scan_ch(uint8_t channel, uint32_t observation_ms);

// Bar graph function
esp_err_t lcd_draw_bar_graph(const uint16_t *values,
                             int count,
                             uint16_t bar_color,
                             uint16_t axis_color,
                             uint16_t background);

// Application entry point
void app_main(void)
{
    // Initialize NVS
    esp_err_t ret = nvs_flash_init();

    if (ret == ESP_ERR_NVS_NO_FREE_PAGES ||
        ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {

        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }

    ESP_ERROR_CHECK(ret);

    // Initialize the screen
    ESP_ERROR_CHECK(lcd_init());
    ESP_ERROR_CHECK(lcd_fill(LCD_BLACK));

    // Initialize Wi-Fi once
    wifi_init();

    uint16_t channel_count[WIFI_CHANNEL_COUNT] = {0};

    while (1) {

        for (uint8_t channel = 1;
            channel <= WIFI_CHANNEL_COUNT;
            channel++) {

            channel_count[channel - 1] =
                wifi_scan_ch(
                    channel,
                    WIFI_OBSERVATION_MS
                );
            ESP_ERROR_CHECK(
                lcd_draw_bar_graph(
                    channel_count,
                    WIFI_CHANNEL_COUNT,
                    LCD_GREEN,
                    LCD_WHITE,
                    LCD_BLACK
                )
            );
        }
    }
}

// Initialize WiFi (only once, ideally)
static void wifi_init(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    esp_netif_t *sta_netif = esp_netif_create_default_wifi_sta();
    assert(sta_netif);

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();

    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());
}

// Scan 5ghz
static uint16_t wifi_scan_5g_ch(uint8_t channel,
                                uint32_t observation_ms)
{
    esp_err_t err;

    err = esp_wifi_set_band_mode(WIFI_BAND_MODE_5G_ONLY);

    if (err != ESP_OK) {
        ESP_LOGE(
            TAG,
            "Unable to select 5 GHz band: %s",
            esp_err_to_name(err)
        );

        return 0;
    }

    return wifi_scan_ch(channel, observation_ms);
}

// Scan 2.4ghz
static uint16_t wifi_scan_2g_ch(uint8_t channel,
                                uint32_t observation_ms)
{
    esp_err_t err;

    err = esp_wifi_set_band_mode(WIFI_BAND_MODE_2G_ONLY);

    if (err != ESP_OK) {
        ESP_LOGE(
            TAG,
            "Unable to select 2.4 GHz band: %s",
            esp_err_to_name(err)
        );

        return 0;
    }

    return wifi_scan_ch(channel, observation_ms);
}

// Scan for station count on the specified channel for the specified ms of time
static uint16_t wifi_scan_ch(uint8_t channel, uint32_t observation_ms)
{
    wifi_scan_config_t scan_config = {
        .ssid = NULL,
        .bssid = NULL,
        .channel = channel,
        .show_hidden = true,
        .scan_type = WIFI_SCAN_TYPE_PASSIVE,
        .scan_time = {
            .passive = observation_ms,
        },
    };

    esp_err_t err = esp_wifi_scan_start(&scan_config, true);

    if (err != ESP_OK) {
        ESP_LOGE(
            TAG,
            "Scan failed on channel %u: %s",
            channel,
            esp_err_to_name(err)
        );

        return 0;
    }

    uint16_t ap_count = 0;

    err = esp_wifi_scan_get_ap_num(&ap_count);

    if (err != ESP_OK) {
        ESP_LOGE(
            TAG,
            "Unable to get AP count for channel %u: %s",
            channel,
            esp_err_to_name(err)
        );

        return 0;
    }

    return ap_count;
}

esp_err_t lcd_draw_bar_graph(const uint16_t *values,
                             int count,
                             uint16_t bar_color,
                             uint16_t axis_color,
                             uint16_t background)
{
    if (values == NULL || count <= 0) {
        return ESP_ERR_INVALID_ARG;
    }

    /*
     * Layout:
     *
     *  0..7    Title
     *  9..143  Graph
     * 144..151 X-axis labels
     *
     * Left margin is reserved for Y-axis ticks.
     */
    const int graph_x = 8;
    const int graph_y = 10;

    const int graph_width  = LCD_WIDTH - graph_x - 1;
    const int graph_height = LCD_HEIGHT - graph_y - 16;

    const int graph_bottom = graph_y + graph_height - 1;
    const int graph_right  = graph_x + graph_width - 1;

    /*
     * Find peak value for automatic scaling.
     *
     * Keep max_value >= 1 to avoid division by zero.
     */
    uint16_t max_value = 1;

    for (int i = 0; i < count; i++) {
        if (values[i] > max_value) {
            max_value = values[i];
        }
    }

    /*
     * Clear display.
     */
    ESP_ERROR_CHECK(
        lcd_fill_rect(
            0,
            0,
            LCD_WIDTH,
            LCD_HEIGHT,
            background
        )
    );

    /*
     * Title.
     */
    lcd_set_cursor(10, 0);

    ESP_ERROR_CHECK(
        lcd_draw_text(
            "WiFi Channels",
            axis_color,
            background
        )
    );

    /*
     * Y axis.
     */
    ESP_ERROR_CHECK(
        lcd_draw_line(
            graph_x,
            graph_y,
            graph_x,
            graph_bottom,
            axis_color
        )
    );

    /*
     * X axis.
     */
    ESP_ERROR_CHECK(
        lcd_draw_line(
            graph_x,
            graph_bottom,
            graph_right,
            graph_bottom,
            axis_color
        )
    );

    /*
     * Horizontal reference lines and Y-axis ticks.
     *
     * Four divisions gives us:
     *
     *       max
     *       3/4
     *       1/2
     *       1/4
     *       0
     */
    const int divisions = 4;

    for (int i = 0; i <= divisions; i++) {

        int y =
            graph_bottom -
            ((graph_height - 1) * i / divisions);

        /*
         * Tick mark.
         */
        ESP_ERROR_CHECK(
            lcd_draw_line(
                graph_x - 2,
                y,
                graph_x,
                y,
                axis_color
            )
        );

        /*
         * Light dotted horizontal reference line.
         *
         * Drawing every other pixel keeps the graph from
         * becoming visually heavy.
         */
        if (i > 0) {
            for (int x = graph_x + 2;
                 x <= graph_right;
                 x += 3) {

                ESP_ERROR_CHECK(
                    lcd_draw_pixel(
                        x,
                        y,
                        axis_color
                    )
                );
            }
        }
    }

    /*
     * Display maximum value at upper left.
     */
    char label[8];

    snprintf(
        label,
        sizeof(label),
        "%u",
        max_value
    );

    lcd_set_cursor(0, graph_y);

    ESP_ERROR_CHECK(
        lcd_draw_text(
            label,
            axis_color,
            background
        )
    );

    /*
     * Determine horizontal spacing.
     */
    int slot_width =
        (graph_width - 2) / count;

    if (slot_width < 1) {
        slot_width = 1;
    }

    /*
     * Draw bars.
     */
    for (int i = 0; i < count; i++) {

        int bar_height =
            ((graph_height - 2) * values[i]) /
            max_value;

        int x =
            graph_x + 2 +
            (i * slot_width);

        int bar_width =
            slot_width - 1;

        if (bar_width < 1) {
            bar_width = 1;
        }

        /*
         * Keep the bar from overwriting the right edge.
         */
        if (x + bar_width > graph_right) {
            bar_width = graph_right - x;
        }

        if (bar_height > 0 &&
            bar_width > 0) {

            int y =
                graph_bottom -
                bar_height;

            ESP_ERROR_CHECK(
                lcd_fill_rect(
                    x,
                    y,
                    bar_width,
                    bar_height,
                    bar_color
                )
            );
        }
    }

    /*
     * Channel tick marks.
     */
    for (int i = 0; i < count; i++) {

        int x =
            graph_x + 2 +
            i * slot_width +
            slot_width / 2;

        ESP_ERROR_CHECK(
            lcd_draw_line(
                x,
                graph_bottom,
                x,
                graph_bottom + 2,
                axis_color
            )
        );
    }

    /*
     * There isn't enough room to label all 13 channels with
     * 5x7 text, so label the most useful reference channels.
     *
     * For 2.4 GHz:
     *      1, 6, 11, 13
     */
    static const int label_channels[] = {
        1, 6, 11, 13
    };

    for (int i = 0;
         i < sizeof(label_channels) /
                 sizeof(label_channels[0]);
         i++) {

        int channel = label_channels[i];

        if (channel > count) {
            continue;
        }

        int index = channel - 1;

        int x =
            graph_x + 2 +
            index * slot_width +
            slot_width / 2;

        snprintf(
            label,
            sizeof(label),
            "%d",
            channel
        );

        /*
         * Center the text approximately beneath the tick.
         */
        int text_width = strlen(label) * 6;

        int text_x =
            x - text_width / 2;

        if (text_x < 0) {
            text_x = 0;
        }

        if (text_x + text_width > LCD_WIDTH) {
            text_x = LCD_WIDTH - text_width;
        }

        lcd_set_cursor(
            text_x,
            graph_bottom + 4
        );

        ESP_ERROR_CHECK(
            lcd_draw_text(
                label,
                axis_color,
                background
            )
        );
    }

    return ESP_OK;
}
