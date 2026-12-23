// Adapter for an initialized ESP-IDF RGB panel with its own framebuffer.
// Implement board_init() in your board file and attach only after panel init.
#include "esp_lcd_panel_ops.h"
#include "esp_err.h"
#include <stdint.h>
static esp_lcd_panel_handle_t panel;
void browser_attach_rgb(esp_lcd_panel_handle_t initialized_panel) {
    panel = initialized_panel;
}
void board_write(int x,int y,int w,int h,const uint16_t *pixels) {
    if (panel) ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(panel,x,y,x+w,y+h,pixels));
}
