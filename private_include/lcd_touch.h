#ifndef LCD_TOUCH_H
#define LCD_TOUCH_H

#include "esp_err.h"

typedef struct {
    int32_t x;
    int32_t y;
    bool pressed;
} lcd_touch_data_t;

esp_err_t lcd_touch_read(lcd_touch_data_t *data);
esp_err_t lcd_touch_install(void);
esp_err_t lcd_touch_uninstall(void);

#endif