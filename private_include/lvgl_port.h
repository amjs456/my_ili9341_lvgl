#ifndef LVGL_PORT_H
#define LVGL_PORT_H

#include "esp_err.h"
#include "lvgl.h"

esp_err_t deinit_lvgl(lv_display_t **out_display);
esp_err_t init_lvgl(lv_display_t **out_display);
esp_err_t register_lvgl_touch(lv_display_t *display);
void lvgl_port_task(void *arg);

#endif
