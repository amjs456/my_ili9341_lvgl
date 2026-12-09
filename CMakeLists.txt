idf_component_register(
    SRCS
        "my_ili9341_lvgl.c"
        "src/lcd_panel.c"
        "src/lcd_touch.c"
        "src/lvgl_port.c"
    
    INCLUDE_DIRS
        "include"

    PRIV_INCLUDE_DIRS
        "private_include"
                
    REQUIRES
        esp_timer
                    
    PRIV_REQUIRES
        esp_driver_spi
        esp_lcd
        esp_lcd_ili9341
)
