#ifndef LCD_PANEL_H
#define LCD_PANEL_H

#include "esp_err.h"

esp_err_t init_spi_bus(void);
esp_err_t init_lcd_panel(void);

#endif