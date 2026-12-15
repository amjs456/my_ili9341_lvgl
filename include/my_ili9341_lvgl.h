#ifndef MY_ILI9341_LVGL_H
#define MY_ILI9341_LVGL_H


#include <sys/lock.h>
#include "display/lv_display.h"
#include "esp_err.h"


#define LCD_HOST SPI2_HOST
#define TOUCH_HOST SPI3_HOST

#define LVGL_TASK_MAX_DELAY_MS 500
#define LVGL_TASK_MIN_DELAY_MS (1000 / CONFIG_FREERTOS_HZ)

extern _lock_t lvgl_api_lock;

esp_err_t my_ili9341_lvgl_init(lv_display_t **out_display);
esp_err_t my_ili9341_lvgl_deinit(lv_display_t **out_display);
void lvgl_port_task(void *arg);

#endif