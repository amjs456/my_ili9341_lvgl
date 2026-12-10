#ifndef LCD_PANEL_H
#define LCD_PANEL_H

#include "esp_err.h"
#include "esp_lcd_types.h"

esp_lcd_panel_io_handle_t get_lcd_panel_io_handle(void);
esp_lcd_panel_handle_t get_lcd_panel_handle(void);
esp_err_t init_lcd_panel(void);
esp_err_t deinit_lcd_panel(void);

#endif