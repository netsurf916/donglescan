#pragma once

#include "esp_err.h"

/*
#define LCD_BLACK       0x0000
#define LCD_WHITE       0xFFFF
#define LCD_RED         0xF800
#define LCD_GREEN       0x07E0
#define LCD_BLUE        0x001F
#define LCD_YELLOW      0xFFE0
#define LCD_CYAN        0x07FF
#define LCD_MAGENTA     0xF81F
*/

#define LCD_BLACK       0x0000
#define LCD_WHITE       0xFFFF
#define LCD_RED         0x00F8
#define LCD_GREEN       0xE007
#define LCD_BLUE        0x1F00
#define LCD_YELLOW      0xE0FF
#define LCD_CYAN        0xFF07
#define LCD_MAGENTA     0x1FF8

#define LCD_HOST        SPI2_HOST

#define LCD_PIN_MOSI    2
#define LCD_PIN_MISO    7
#define LCD_PIN_SCLK    6
#define LCD_PIN_CS      10
#define LCD_PIN_DC      3
#define LCD_PIN_RST     1
#define LCD_PIN_BL      0

#define LCD_WIDTH       160
#define LCD_HEIGHT      80

/* The 80x160 glass is offset inside the ST7735's 132x162 GRAM.  These are
 * the offsets after rotating the panel into its 160x80 landscape layout. */
#define LCD_X_GAP       1
#define LCD_Y_GAP       26

esp_err_t lcd_init(void);
esp_err_t lcd_fill(uint16_t color);

void lcd_set_cursor(int x, int y);
void lcd_get_cursor(int *x, int *y);
void lcd_cursor_reset(void);
void lcd_cursor_linefeed(void);
void lcd_cursor_carriagereturn(void);
void lcd_cursor_crlf(void);
void lcd_update_cursor(void);

esp_err_t lcd_draw_char(char c, uint16_t fg, uint16_t bg);
esp_err_t lcd_draw_text(const char *text, uint16_t fg, uint16_t bg);

esp_err_t lcd_draw_pixel(int x, int y, uint16_t color);

esp_err_t lcd_draw_line(int x0, int y0,
                        int x1, int y1,
                        uint16_t color);

esp_err_t lcd_fill_rect(int x, int y,
                        int width, int height,
                        uint16_t color);
