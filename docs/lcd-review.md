# T-Dongle C5 LCD implementation review

The board documentation, schematic, and LilyGO examples identify the display
as an SPI ST7735-family 0.96-inch panel with an 80 x 160 visible area.  The
existing pin assignments match LilyGO's board definition: MOSI 2, SCLK 6,
chip-select 10, data/command 3, reset 1, and active-low backlight 0.  MISO 7 is
routed by the board but is not needed for display writes.

## Findings

1. **The visible glass does not start at ST7735 GRAM address (0, 0).**  The
   controller has 132 x 162 display RAM while this module exposes only 80 x
   160 pixels.  LilyGO's landscape rotation therefore needs the module offset
   `(1, 26)`.  Without `esp_lcd_panel_set_gap`, a nominal 160 x 80 fill is
   clipped/shifted and cannot cover the visible screen.
2. **SPI bitmap submission is asynchronous.**  ESP-IDF requires a color buffer
   to remain valid until `on_color_trans_done`.  `lcd_draw_char` previously
   submitted a stack array and immediately returned; subsequent calls reused
   that memory while DMA could still be transmitting it.  This explains
   missing, torn, or repeated glyphs.  All draws now wait for the registered
   completion callback before their buffers may be reused.  The callback sets
   a small `volatile` completion flag, avoiding a dependency on FreeRTOS
   semaphore headers in the LCD module.
3. **Rotation and color representation are intentional.**  Swap-XY plus
   X-mirror corresponds to LilyGO's landscape rotation.  The public RGB565
   constants are byte-swapped for the byte stream sent over SPI (for example,
   red is `0x001f` in host memory); changing them to conventional host-order
   RGB565 would swap red and blue with the current ESP LCD configuration.
4. **Cursor boundary handling had an off-by-one.**  A linefeed landing exactly
   at y=80 was retained even though it is outside the display.  Character
   drawing also did not reject negative or right-edge-overflow coordinates,
   and carriage returns embedded in strings were rendered as `?`.

## References

- LilyGO T-Dongle C5 product sources and examples:
  <https://github.com/Xinyuan-LilyGO/LilyGo-T-Dongle-C5>
- Espressif ESP-IDF LCD programming guide (SPI panel I/O and transfer-done
  callback):
  <https://docs.espressif.com/projects/esp-idf/en/stable/esp32c5/api-reference/peripherals/lcd/index.html>
- Espressif `esp_lcd_panel_ops.h` API (`draw_bitmap`, `set_gap`, rotation):
  <https://github.com/espressif/esp-idf/blob/master/components/esp_lcd/include/esp_lcd_panel_ops.h>
- Sitronix ST7735 controller datasheet (132 x 162 frame memory and CASET/RASET
  addressing):
  <https://www.displayfuture.com/Display/datasheet/controller/ST7735.pdf>
- Waveshare ESP-IDF ST7735 panel component used by this project:
  <https://components.espressif.com/components/waveshare/esp_lcd_st7735>
