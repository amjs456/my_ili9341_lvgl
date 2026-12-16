#include "lcd_touch.h"

#include "esp_lcd_panel_io.h"
#include "my_ili9341_lvgl.h"
#include "driver/spi_common.h"
#include "esp_err.h"
#include "esp_lcd_io_spi.h"
#include "esp_lcd_touch.h"
#include "esp_lcd_touch_xpt2046.h"
#include "esp_lcd_types.h"
#include "esp_log.h"
#include "sdkconfig.h"
#include "stdio.h"
#include <stddef.h>
#include <stdint.h>
#include <sys/param.h>
#include <sys/unistd.h>

static const char *TAG = "lcd_touch";

static esp_lcd_panel_io_handle_t tp_io_handle;
static esp_lcd_touch_handle_t tp;

static bool spi_bus_initialized = false;

esp_lcd_panel_io_handle_t get_tp_io_handle(){
    return tp_io_handle;
}

esp_lcd_touch_handle_t get_tp(){
    return tp;
}

static const esp_lcd_touch_config_t tp_cfg = {
    .x_max = CONFIG_LCD_H_RES,
    .y_max = CONFIG_LCD_V_RES,
    .rst_gpio_num = -1,
    .int_gpio_num = -1,
    .flags = {
        .swap_xy = 1,
        .mirror_x = 0,
        .mirror_y = 0,
    }
};


static const spi_bus_config_t touch_bus_config = {
    .sclk_io_num = CONFIG_ILI9341_TOUCH_CLK,
    .mosi_io_num = CONFIG_ILI9341_TOUCH_DIN,
    .miso_io_num = CONFIG_ILI9341_TOUCH_DO,
    .quadhd_io_num = -1,
    .quadwp_io_num = -1,
    .max_transfer_sz = 64,
};


esp_err_t lcd_touch_read(lcd_touch_data_t *data){
    if(data == NULL){
        return ESP_ERR_INVALID_ARG;
    }

    *data = (lcd_touch_data_t){0};

    if(tp == NULL){
        return ESP_ERR_INVALID_STATE;
    }

    uint16_t raw_x = 0;
    uint16_t raw_y = 0;
    uint8_t count = 0;

    esp_err_t err = esp_lcd_touch_read_data(tp);

    if(err != ESP_OK) return err;

    if(esp_lcd_touch_get_coordinates(tp, &raw_x, &raw_y, NULL, &count, 1) > 0){
        int32_t x = ((int32_t)raw_x - 29) * 283 / 188 + 18;
        int32_t y = ((int32_t)raw_y - 111) * 90 / 110 + 80;

        data->x = x;
        data->y = y;
        data->pressed = true;
    }

    return ESP_OK;
}


esp_err_t lcd_touch_install(){
    if(spi_bus_initialized || tp_io_handle != NULL || tp != NULL) return ESP_ERR_INVALID_STATE;

    esp_err_t err = spi_bus_initialize(TOUCH_HOST, &touch_bus_config, SPI_DMA_CH_AUTO);
    if(err != ESP_OK){
        ESP_LOGE(TAG, "spi_bus_initialize failed: %s", esp_err_to_name(err));
        goto cleanup;
    }

    spi_bus_initialized = true;

    esp_lcd_panel_io_spi_config_t tp_io_config = 
        ESP_LCD_TOUCH_IO_SPI_XPT2046_CONFIG(
            CONFIG_ILI9341_TOUCH_CS
        );
    err = esp_lcd_new_panel_io_spi(TOUCH_HOST, &tp_io_config, &tp_io_handle);
    if(err != ESP_OK){
        ESP_LOGE(TAG, "esp_lcd_new_panel_io_spi failed: %s", esp_err_to_name(err));
        goto cleanup;
    }
    err = esp_lcd_touch_new_spi_xpt2046(tp_io_handle, &tp_cfg, &tp);
    if(err != ESP_OK){
        ESP_LOGE(TAG, "esp_lcd_touch_new_spi_xpt2046: %s", esp_err_to_name(err));
        goto cleanup;
    }

    return ESP_OK;

cleanup:
    {
        esp_err_t inner_err;
        inner_err = lcd_touch_uninstall();
        if(inner_err != ESP_OK){
            ESP_LOGE(TAG, "Uninstall lcd touch failed: %s", esp_err_to_name(inner_err));
        }
        return err;
    }
}

esp_err_t lcd_touch_uninstall(){
    esp_err_t err;
    if(tp != NULL){
        err = esp_lcd_touch_del(tp);
        if(err != ESP_OK){
            ESP_LOGE(TAG, "lcd touch delete failed: %s", esp_err_to_name(err));
            return err;
        }
        tp = NULL;
    }

    if(tp_io_handle != NULL){
        err = esp_lcd_panel_io_del(tp_io_handle);
        if(err != ESP_OK){
            ESP_LOGE(TAG, "lcd panel io delete failed");
            return err;
        }
        tp_io_handle = NULL;
    } 
    
    if(spi_bus_initialized){
        err = spi_bus_free(TOUCH_HOST);
        if(err != ESP_OK){
            ESP_LOGE(TAG, "spi bus free failed");
            return err;
        }
        spi_bus_initialized = false;
    }

    return ESP_OK;
}