#include "lvgl.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int tap(int x, int y);
int navigate(void);
int home(void);
#define W 480
#define H 800
#ifdef ESP_PLATFORM
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
static uint32_t ticks(void) { return esp_timer_get_time() / 1000; }
__attribute__((weak)) void board_init(void) {
  puts("HEADLESS: attach board driver for LCD output");
}
void board_write(int x,int y,int w,int h,const uint16_t *rgb);
__attribute__((weak)) int board_tap(int *x, int *y) {
  (void)x;
  (void)y;
  return 0;
}
#else
#include <time.h>
static uint32_t ticks(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (uint32_t)(t.tv_sec * 1000 + t.tv_nsec / 1000000);
}
static uint16_t screen[H][W];
static void board_write(int x, int y, int w, int h, const uint16_t *rgb) {
  for (int i = 0; i < h; i++)
    memcpy(&screen[y + i][x], rgb + i * w, w * 2);
}
#endif
static void flush(lv_display_t *d, const lv_area_t *r, uint8_t *bytes) {
  board_write(r->x1, r->y1, lv_area_get_width(r), lv_area_get_height(r),
              (const uint16_t *)bytes);
  lv_display_flush_ready(d);
}
static int init(void) {
  lv_init();
  lv_tick_set_cb(ticks);
  lv_display_t *d = lv_display_create(W, H);
  static uint32_t lines[W * 8];
  lv_display_set_color_format(d, LV_COLOR_FORMAT_RGB565);
  lv_display_set_buffers(d, lines, NULL, sizeof lines,
                         LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(d, flush);
  return home();
}
#ifdef ESP_PLATFORM
static void browser(void *arg) {
  board_init();
  if (!init()) {
    puts("Init failed");
    vTaskDelete(NULL);
    return;
  }
  for (;;) {
    int x, y;
    if (board_tap(&x, &y))
      tap(x, y);
    navigate();
    lv_timer_handler();
    vTaskDelay(pdMS_TO_TICKS(20) + 1);
  }
}
void app_main(void) {
  if (xTaskCreate(browser, "browser", 32768, NULL, 4, NULL) != pdPASS)
    puts("Browser stack allocation failed");
}
#else
int main(int argc, char **argv) {
  if (!init())
    return 1;
  for (int i = 1; i < argc; i++) {
    lv_refr_now(NULL);
    int x, y;
    if (sscanf(argv[i], "%d,%d", &x, &y) == 2) {
      if (!tap(x, y))
        return 2;
      continue;
    }
    FILE *f = fopen(argv[i], "wb");
    if (!f)
      return 3;
    fprintf(f, "P6\n480 800\n255\n");
    for (int j = 0; j < H; j++)
      for (int k = 0; k < W; k++) {
        uint16_t c = screen[j][k];
        fputc((c >> 11) * 255 / 31, f);
        fputc(((c >> 5) & 63) * 255 / 63, f);
        fputc((c & 31) * 255 / 31, f);
      }
    fclose(f);
  }
  return 0;
}
#endif
