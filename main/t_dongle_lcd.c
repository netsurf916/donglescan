#include "driver/gpio.h"
#include "driver/spi_master.h"

#include "esp_err.h"
#include "esp_log.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_st7735.h"

#include "t_dongle_lcd.h"

#include <stdlib.h>

static const char *TAG = "lcd";

static esp_lcd_panel_handle_t panel = NULL;
static volatile bool color_transfer_done = false;

static uint16_t lcd_framebuffer[LCD_WIDTH * LCD_HEIGHT];

static bool lcd_color_transfer_done(esp_lcd_panel_io_handle_t panel_io,
                                    esp_lcd_panel_io_event_data_t *edata,
                                    void *user_ctx);

static esp_err_t lcd_draw_bitmap(int x_start, int y_start, int x_end,
                                 int y_end, const void *pixels);

/* 5x7 font, printable ASCII characters 0x20 through 0x7E.
 *
 * Each character consists of five columns.
 * Bit 0 is the top pixel; bit 6 is the bottom pixel.
 */
static const uint8_t font_width = 6;    // Five glyph columns plus right spacing
static const uint8_t font_height = 9;   // Top spacing, seven glyph rows, bottom spacing
static const uint8_t line_start_x = 1;  // start 1 pixel in for readability
static const uint8_t line_start_y = 4;  // Start 3 pixels down for overall spacing
static int lcd_cursor_x = line_start_x; // X cursor index
static int lcd_cursor_y = line_start_y; // Y cursor index
static const uint8_t font_5x7[95][5] = {
    /* 20 ' ' */ {0x00, 0x00, 0x00, 0x00, 0x00},
    /* 21 '!' */ {0x00, 0x00, 0x5F, 0x00, 0x00},
    /* 22 '"' */ {0x00, 0x07, 0x00, 0x07, 0x00},
    /* 23 '#' */ {0x14, 0x7F, 0x14, 0x7F, 0x14},
    /* 24 '$' */ {0x24, 0x2A, 0x7F, 0x2A, 0x12},
    /* 25 '%' */ {0x23, 0x13, 0x08, 0x64, 0x62},
    /* 26 '&' */ {0x36, 0x49, 0x55, 0x22, 0x50},
    /* 27 ''' */ {0x00, 0x05, 0x03, 0x00, 0x00},
    /* 28 '(' */ {0x00, 0x1C, 0x22, 0x41, 0x00},
    /* 29 ')' */ {0x00, 0x41, 0x22, 0x1C, 0x00},
    /* 2A '*' */ {0x14, 0x08, 0x3E, 0x08, 0x14},
    /* 2B '+' */ {0x08, 0x08, 0x3E, 0x08, 0x08},
    /* 2C ',' */ {0x00, 0x50, 0x30, 0x00, 0x00},
    /* 2D '-' */ {0x08, 0x08, 0x08, 0x08, 0x08},
    /* 2E '.' */ {0x00, 0x60, 0x60, 0x00, 0x00},
    /* 2F '/' */ {0x20, 0x10, 0x08, 0x04, 0x02},

    /* 30 '0' */ {0x3E, 0x51, 0x49, 0x45, 0x3E},
    /* 31 '1' */ {0x00, 0x42, 0x7F, 0x40, 0x00},
    /* 32 '2' */ {0x42, 0x61, 0x51, 0x49, 0x46},
    /* 33 '3' */ {0x21, 0x41, 0x45, 0x4B, 0x31},
    /* 34 '4' */ {0x18, 0x14, 0x12, 0x7F, 0x10},
    /* 35 '5' */ {0x27, 0x45, 0x45, 0x45, 0x39},
    /* 36 '6' */ {0x3C, 0x4A, 0x49, 0x49, 0x30},
    /* 37 '7' */ {0x01, 0x71, 0x09, 0x05, 0x03},
    /* 38 '8' */ {0x36, 0x49, 0x49, 0x49, 0x36},
    /* 39 '9' */ {0x06, 0x49, 0x49, 0x29, 0x1E},
    /* 3A ':' */ {0x00, 0x36, 0x36, 0x00, 0x00},
    /* 3B ';' */ {0x00, 0x56, 0x36, 0x00, 0x00},
    /* 3C '<' */ {0x08, 0x14, 0x22, 0x41, 0x00},
    /* 3D '=' */ {0x14, 0x14, 0x14, 0x14, 0x14},
    /* 3E '>' */ {0x00, 0x41, 0x22, 0x14, 0x08},
    /* 3F '?' */ {0x02, 0x01, 0x51, 0x09, 0x06},
    /* 40 '@' */ {0x32, 0x49, 0x79, 0x41, 0x3E},

    /* 41 'A' */ {0x7E, 0x11, 0x11, 0x11, 0x7E},
    /* 42 'B' */ {0x7F, 0x49, 0x49, 0x49, 0x36},
    /* 43 'C' */ {0x3E, 0x41, 0x41, 0x41, 0x22},
    /* 44 'D' */ {0x7F, 0x41, 0x41, 0x22, 0x1C},
    /* 45 'E' */ {0x7F, 0x49, 0x49, 0x49, 0x41},
    /* 46 'F' */ {0x7F, 0x09, 0x09, 0x09, 0x01},
    /* 47 'G' */ {0x3E, 0x41, 0x49, 0x49, 0x7A},
    /* 48 'H' */ {0x7F, 0x08, 0x08, 0x08, 0x7F},
    /* 49 'I' */ {0x00, 0x41, 0x7F, 0x41, 0x00},
    /* 4A 'J' */ {0x20, 0x40, 0x41, 0x3F, 0x01},
    /* 4B 'K' */ {0x7F, 0x08, 0x14, 0x22, 0x41},
    /* 4C 'L' */ {0x7F, 0x40, 0x40, 0x40, 0x40},
    /* 4D 'M' */ {0x7F, 0x02, 0x0C, 0x02, 0x7F},
    /* 4E 'N' */ {0x7F, 0x04, 0x08, 0x10, 0x7F},
    /* 4F 'O' */ {0x3E, 0x41, 0x41, 0x41, 0x3E},
    /* 50 'P' */ {0x7F, 0x09, 0x09, 0x09, 0x06},
    /* 51 'Q' */ {0x3E, 0x41, 0x51, 0x21, 0x5E},
    /* 52 'R' */ {0x7F, 0x09, 0x19, 0x29, 0x46},
    /* 53 'S' */ {0x46, 0x49, 0x49, 0x49, 0x31},
    /* 54 'T' */ {0x01, 0x01, 0x7F, 0x01, 0x01},
    /* 55 'U' */ {0x3F, 0x40, 0x40, 0x40, 0x3F},
    /* 56 'V' */ {0x1F, 0x20, 0x40, 0x20, 0x1F},
    /* 57 'W' */ {0x3F, 0x40, 0x38, 0x40, 0x3F},
    /* 58 'X' */ {0x63, 0x14, 0x08, 0x14, 0x63},
    /* 59 'Y' */ {0x07, 0x08, 0x70, 0x08, 0x07},
    /* 5A 'Z' */ {0x61, 0x51, 0x49, 0x45, 0x43},

    /* 5B '[' */ {0x00, 0x7F, 0x41, 0x41, 0x00},
    /* 5C '\' */ {0x02, 0x04, 0x08, 0x10, 0x20},
    /* 5D ']' */ {0x00, 0x41, 0x41, 0x7F, 0x00},
    /* 5E '^' */ {0x04, 0x02, 0x01, 0x02, 0x04},
    /* 5F '_' */ {0x40, 0x40, 0x40, 0x40, 0x40},
    /* 60 '`' */ {0x00, 0x01, 0x02, 0x04, 0x00},

    /* 61 'a' */ {0x20, 0x54, 0x54, 0x54, 0x78},
    /* 62 'b' */ {0x7F, 0x48, 0x44, 0x44, 0x38},
    /* 63 'c' */ {0x38, 0x44, 0x44, 0x44, 0x20},
    /* 64 'd' */ {0x38, 0x44, 0x44, 0x48, 0x7F},
    /* 65 'e' */ {0x38, 0x54, 0x54, 0x54, 0x18},
    /* 66 'f' */ {0x08, 0x7E, 0x09, 0x01, 0x02},
    /* 67 'g' */ {0x0C, 0x52, 0x52, 0x52, 0x3E},
    /* 68 'h' */ {0x7F, 0x08, 0x04, 0x04, 0x78},
    /* 69 'i' */ {0x00, 0x44, 0x7D, 0x40, 0x00},
    /* 6A 'j' */ {0x20, 0x40, 0x44, 0x3D, 0x00},
    /* 6B 'k' */ {0x7F, 0x10, 0x28, 0x44, 0x00},
    /* 6C 'l' */ {0x00, 0x41, 0x7F, 0x40, 0x00},
    /* 6D 'm' */ {0x7C, 0x04, 0x18, 0x04, 0x78},
    /* 6E 'n' */ {0x7C, 0x08, 0x04, 0x04, 0x78},
    /* 6F 'o' */ {0x38, 0x44, 0x44, 0x44, 0x38},
    /* 70 'p' */ {0x7C, 0x14, 0x14, 0x14, 0x08},
    /* 71 'q' */ {0x08, 0x14, 0x14, 0x18, 0x7C},
    /* 72 'r' */ {0x7C, 0x08, 0x04, 0x04, 0x08},
    /* 73 's' */ {0x48, 0x54, 0x54, 0x54, 0x20},
    /* 74 't' */ {0x04, 0x3F, 0x44, 0x40, 0x20},
    /* 75 'u' */ {0x3C, 0x40, 0x40, 0x20, 0x7C},
    /* 76 'v' */ {0x1C, 0x20, 0x40, 0x20, 0x1C},
    /* 77 'w' */ {0x3C, 0x40, 0x30, 0x40, 0x3C},
    /* 78 'x' */ {0x44, 0x28, 0x10, 0x28, 0x44},
    /* 79 'y' */ {0x0C, 0x50, 0x50, 0x50, 0x3C},
    /* 7A 'z' */ {0x44, 0x64, 0x54, 0x4C, 0x44},

    /* 7B '{' */ {0x00, 0x08, 0x36, 0x41, 0x00},
    /* 7C '|' */ {0x00, 0x00, 0x7F, 0x00, 0x00},
    /* 7D '}' */ {0x00, 0x41, 0x36, 0x08, 0x00},
    /* 7E '~' */ {0x08, 0x04, 0x08, 0x10, 0x08},
};

esp_err_t lcd_init(void)
{
    esp_err_t err;

    /*
     * Backlight is active LOW on the T-Dongle-C5.
     * Keep it off during initialization.
     */
    gpio_config_t bl_cfg = {
        .pin_bit_mask = 1ULL << LCD_PIN_BL,
        .mode = GPIO_MODE_OUTPUT,
    };

    ESP_ERROR_CHECK(gpio_config(&bl_cfg));
    gpio_set_level(LCD_PIN_BL, 1);

    /*
     * SPI bus used by the ST7735.
     */
    spi_bus_config_t bus_cfg = {
        .mosi_io_num = LCD_PIN_MOSI,
        .miso_io_num = LCD_PIN_MISO,
        .sclk_io_num = LCD_PIN_SCLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = LCD_WIDTH * LCD_HEIGHT * sizeof(uint16_t),
    };

    err = spi_bus_initialize(LCD_HOST, &bus_cfg, SPI_DMA_CH_AUTO);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "spi_bus_initialize failed: %s",
                 esp_err_to_name(err));
        return err;
    }

    /*
     * LCD control channel over SPI.
     */
    esp_lcd_panel_io_handle_t io = NULL;

    esp_lcd_panel_io_spi_config_t io_cfg = {
        .dc_gpio_num = LCD_PIN_DC,
        .cs_gpio_num = LCD_PIN_CS,
        .pclk_hz = 20 * 1000 * 1000,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .spi_mode = 0,
        .trans_queue_depth = 10,
    };

    err = esp_lcd_new_panel_io_spi(
        (esp_lcd_spi_bus_handle_t)LCD_HOST,
        &io_cfg,
        &io
    );

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_lcd_new_panel_io_spi failed: %s",
                 esp_err_to_name(err));
        return err;
    }

    const esp_lcd_panel_io_callbacks_t io_callbacks = {
        .on_color_trans_done = lcd_color_transfer_done,
    };
    err = esp_lcd_panel_io_register_event_callbacks(
        io, &io_callbacks, (void *)&color_transfer_done);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "registering LCD transfer callback failed: %s",
                 esp_err_to_name(err));
        return err;
    }

    /*
     * ST7735 controller.
     */
    esp_lcd_panel_dev_config_t panel_cfg = {
        .reset_gpio_num = LCD_PIN_RST,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_BGR,
        .bits_per_pixel = 16,
    };

    err = esp_lcd_new_panel_st7735(io, &panel_cfg, &panel);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_lcd_new_panel_st7735 failed: %s",
                 esp_err_to_name(err));
        return err;
    }

    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel));

    /*
     * The LilyGO Arduino example uses rotation 3.
     * Equivalent orientation may require swap/mirror adjustment.
     */
    ESP_ERROR_CHECK(esp_lcd_panel_swap_xy(panel, true));
    ESP_ERROR_CHECK(esp_lcd_panel_mirror(panel, true, false));
    ESP_ERROR_CHECK(esp_lcd_panel_set_gap(panel, LCD_X_GAP, LCD_Y_GAP));

    /*
     * Set the inversion to enabled
     */
    ESP_ERROR_CHECK(esp_lcd_panel_invert_color(panel, true));

    /*
     * Turn display on, then enable backlight.
     */
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel, true));

    gpio_set_level(LCD_PIN_BL, 0);

    ESP_LOGI(TAG, "T-Dongle-C5 LCD initialized");

    return ESP_OK;
}

/* esp_lcd's SPI color transfers are asynchronous.  In particular, a text
 * glyph must not leave the stack while DMA is still reading it. */
static bool lcd_color_transfer_done(esp_lcd_panel_io_handle_t panel_io,
                                    esp_lcd_panel_io_event_data_t *edata,
                                    void *user_ctx)
{
    (void)panel_io;
    (void)edata;

    *(volatile bool *)user_ctx = true;
    return false;
}

static esp_err_t lcd_draw_bitmap(int x_start, int y_start, int x_end,
                                 int y_end, const void *pixels)
{
    if (panel == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    color_transfer_done = false;
    esp_err_t err = esp_lcd_panel_draw_bitmap(panel, x_start, y_start,
                                               x_end, y_end, pixels);
    if (err != ESP_OK) {
        return err;
    }

    /* The longest transfer is a full frame (about 10 ms at 20 MHz).  Polling
     * here keeps the pixel-buffer lifetime rule local without coupling this
     * small driver to FreeRTOS synchronization APIs. */
    while (!color_transfer_done) {
    }

    return ESP_OK;
}

esp_err_t lcd_fill(uint16_t color)
{
    static uint16_t pixels[LCD_WIDTH * LCD_HEIGHT];

    for (size_t i = 0; i < LCD_WIDTH * LCD_HEIGHT; i++) {
        pixels[i] = color;
    }

    return lcd_draw_bitmap(
        0,
        0,
        LCD_WIDTH,
        LCD_HEIGHT,
        pixels
    );
}

void lcd_set_cursor(int x, int y)
{
    lcd_cursor_x = x;
    lcd_cursor_y = y;
}


void lcd_get_cursor(int *x, int *y)
{
    if (x != NULL) {
        *x = lcd_cursor_x;
    }

    if (y != NULL) {
        *y = lcd_cursor_y;
    }
}

void lcd_cursor_reset(void)
{
    lcd_cursor_x = line_start_x;
    lcd_cursor_y = line_start_y;
}

void lcd_cursor_linefeed(void)
{
    lcd_cursor_y += font_height;

    if ((lcd_cursor_y + font_height) >= LCD_HEIGHT) {
        lcd_cursor_y = line_start_y;
    }
}

void lcd_cursor_carriagereturn(void)
{
    lcd_cursor_x = line_start_x;
}

void lcd_cursor_crlf(void)
{
    lcd_cursor_linefeed();
    lcd_cursor_carriagereturn();
}

void lcd_update_cursor(void)
{
    lcd_cursor_x += font_width;

    if (lcd_cursor_x + font_width > LCD_WIDTH) {
        lcd_cursor_x = line_start_x;
        lcd_cursor_linefeed();
    }
}

esp_err_t lcd_draw_char(char c, uint16_t fg, uint16_t bg)
{
    if (c < 0x20 || c > 0x7E) {
        c = '?';
    }

    const int left_spacing = lcd_cursor_x == line_start_x ? 1 : 0;
    const int draw_x = lcd_cursor_x - left_spacing;
    const int draw_width = font_width + left_spacing;

    /*
    if (draw_x < 0 || lcd_cursor_y < 0 ||
        draw_x + draw_width > LCD_WIDTH ||
        lcd_cursor_y + font_height > LCD_HEIGHT) {
        return ESP_ERR_INVALID_SIZE;
    }
    */

    const uint8_t *glyph = font_5x7[(uint8_t)c - 0x20];

    uint16_t pixels[(font_width + 1) * font_height];

    for (int py = 0; py < font_height; py++) {
        for (int px = 0; px < draw_width; px++) {
            uint16_t color = bg;
            const int glyph_x = px - left_spacing;

            if (glyph_x >= 0 && glyph_x < (font_width - 1) &&
                py > 0 && py < (font_height - 1)) {
                if (glyph[glyph_x] & (1U << (py - 1))) {
                    color = fg;
                }
            }

            pixels[(py * draw_width) + px] = color;
        }
    }

    esp_err_t err = lcd_draw_bitmap(
        draw_x,
        lcd_cursor_y,
        draw_x + draw_width,
        lcd_cursor_y + font_height,
        pixels
    );

    if (err == ESP_OK) {
        lcd_update_cursor();
    }

    return err;
}

esp_err_t lcd_draw_text(const char *text, uint16_t fg, uint16_t bg)
{
    if (text == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    while (*text != '\0') {
        if (*text == '\n') {
            lcd_cursor_crlf();
            text++;
            continue;
        }
        if (*text == '\r') {
            lcd_cursor_carriagereturn();
            text++;
            continue;
        }
        esp_err_t err = lcd_draw_char(*text, fg, bg);
        if (err != ESP_OK) {
            return err;
        }
        text++;
    }

    return ESP_OK;
}

esp_err_t lcd_draw_pixel(int x, int y, uint16_t color)
{
    if (x < 0 || x >= LCD_WIDTH ||
        y < 0 || y >= LCD_HEIGHT) {
        return ESP_ERR_INVALID_ARG;
    }

    return lcd_draw_bitmap(
        x,
        y,
        x + 1,
        y + 1,
        &color
    );
}

esp_err_t lcd_fill_rect(int x, int y,
                        int width, int height,
                        uint16_t color)
{
    if (width <= 0 || height <= 0) {
        return ESP_ERR_INVALID_ARG;
    }

    if (x < 0 || y < 0 ||
        x + width > LCD_WIDTH ||
        y + height > LCD_HEIGHT) {
        return ESP_ERR_INVALID_ARG;
    }

    /*
     * Use a single scanline so we don't need a potentially large
     * temporary framebuffer.
     */
    uint16_t row[LCD_WIDTH];

    for (int i = 0; i < width; i++) {
        row[i] = color;
    }

    for (int py = y; py < y + height; py++) {
        esp_err_t err = lcd_draw_bitmap(
            x,
            py,
            x + width,
            py + 1,
            row
        );

        if (err != ESP_OK) {
            return err;
        }
    }

    return ESP_OK;
}

esp_err_t lcd_draw_line(int x0, int y0,
                        int x1, int y1,
                        uint16_t color)
{
    int dx = abs(x1 - x0);
    int sx = x0 < x1 ? 1 : -1;

    int dy = -abs(y1 - y0);
    int sy = y0 < y1 ? 1 : -1;

    int err = dx + dy;

    while (1) {
        esp_err_t ret = lcd_draw_pixel(x0, y0, color);

        if (ret != ESP_OK) {
            return ret;
        }

        if (x0 == x1 && y0 == y1) {
            break;
        }

        int e2 = 2 * err;

        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }

        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }

    return ESP_OK;
}
