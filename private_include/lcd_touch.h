#ifndef LCD_TOUCH_H
#define LCD_TOUCH_H

#include "esp_err.h"
#include "esp_lcd_types.h"
#include "esp_lcd_touch.h"

typedef struct {
    int32_t x;
    int32_t y;
    bool pressed;
} lcd_touch_data_t;

esp_err_t lcd_touch_read(lcd_touch_data_t *data);
esp_lcd_panel_io_handle_t get_tp_io_handle(void);
esp_lcd_touch_handle_t get_tp(void);
esp_err_t lcd_touch_install(void);
esp_err_t lcd_touch_uninstall(void);

#endif