#include "lcd_panel.h"

#include "my_ili9341_lvgl.h"

#include "driver/spi_common.h"
#include "esp_err.h"
#include "esp_lcd_io_spi.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_dev.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_types.h"
#include "esp_log.h"
#include "sdkconfig.h"
#include "esp_lcd_ili9341.h"
#include <stddef.h>
#include <stdint.h>
#include <sys/param.h>
#include <sys/unistd.h>

static const char *TAG = "lcd_panel";


static esp_lcd_panel_io_handle_t io_handle;
static esp_lcd_panel_handle_t panel_handle;

static bool spi_bus_initialized = false;

esp_lcd_panel_io_handle_t get_lcd_panel_io_handle(){
    return io_handle;
}

esp_lcd_panel_handle_t get_lcd_panel_handle(){
    return panel_handle;
}

static const spi_bus_config_t bus_config = {
    .sclk_io_num = CONFIG_ILI9341_SPI_SCK_GPIO,
    .mosi_io_num = CONFIG_ILI9341_SPI_MOSI_GPIO,
    .miso_io_num = CONFIG_ILI9341_SPI_MISO_GPIO,
    .quadhd_io_num = -1,
    .quadwp_io_num = -1,
    .max_transfer_sz = CONFIG_LCD_H_RES * 80 * sizeof(uint16_t),
};


static const esp_lcd_panel_io_spi_config_t io_config = {
    .dc_gpio_num = CONFIG_ILI9341_SPI_DC_GPIO,
    .cs_gpio_num = CONFIG_ILI9341_SPI_CS_GPIO,
    .pclk_hz = CONFIG_LCD_PIXEL_CLOCK_HZ,
    .lcd_cmd_bits = CONFIG_LCD_CMD_BITS,
    .lcd_param_bits = CONFIG_LCD_PARAM_BITS,
    .spi_mode = 0,
    .trans_queue_depth = 10,
};


static const esp_lcd_panel_dev_config_t panel_config = {
    .reset_gpio_num = CONFIG_ILI9341_SPI_RST_GPIO,
    .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_BGR,
    .bits_per_pixel = 16,
};



static esp_err_t init_spi_bus(void){
    esp_err_t err = spi_bus_initialize(LCD_HOST, &bus_config, SPI_DMA_CH_AUTO);
    if(err != ESP_OK){
        ESP_LOGE(TAG, "spi_bus_initialize failed: %s", esp_err_to_name(err));
        return err;
    }
    spi_bus_initialized = true;
    return ESP_OK;
}

static esp_err_t install_panel_io(void){
    esp_err_t err = esp_lcd_new_panel_io_spi(LCD_HOST, &io_config, &io_handle);
    if(err != ESP_OK){
        ESP_LOGE(TAG, "esp_lcd_new_panel_io_spi failed: %s", esp_err_to_name(err));
        return err;
    }
    return ESP_OK;
}

static esp_err_t install_lcd_panel(void){
    esp_err_t err = esp_lcd_new_panel_ili9341(io_handle, &panel_config, &panel_handle);
    if(err != ESP_OK){
        ESP_LOGE(TAG, "esp_lcd_new_panel_ili9341 failed: %s", esp_err_to_name(err));
        return err;
    }

    err = esp_lcd_panel_reset(panel_handle);
    if(err != ESP_OK){
        ESP_LOGE(TAG, "esp_lcd_panel_reset failed: %s", esp_err_to_name(err));
        return err;
    }

    err = esp_lcd_panel_init(panel_handle);
    if(err != ESP_OK){
        ESP_LOGE(TAG, "esp_lcd_panel_init failed: %s", esp_err_to_name(err));
        return err;
    }

    err = esp_lcd_panel_swap_xy(panel_handle, true);
    if(err != ESP_OK){
        ESP_LOGE(TAG, "esp_lcd_panel_swap_xy failed: %s", esp_err_to_name(err));
        return err;
    }

    err = esp_lcd_panel_mirror(panel_handle, true, true);
    if(err != ESP_OK){
        ESP_LOGE(TAG, "esp_lcd_panel_mirror failed: %s", esp_err_to_name(err));
        return err;
    }

    err = esp_lcd_panel_disp_on_off(panel_handle, true);
    if(err != ESP_OK){
        ESP_LOGE(TAG, "esp_lcd_panel_disp_on_off failed");
        return err;
    }
    return ESP_OK;
}

static esp_err_t uninstall_lcd_panel(void){
    esp_err_t err;
    if(panel_handle != NULL){
        err = esp_lcd_panel_del(panel_handle);
        if(err == ESP_OK){
            panel_handle = NULL;
        } else {
            ESP_LOGE(TAG, "panel handle delete failed");
            return err;
        }
    }
    
    if(panel_handle == NULL && io_handle != NULL){
        err = esp_lcd_panel_io_del(io_handle);
        if(err == ESP_OK){
            io_handle = NULL;
        } else {
            ESP_LOGE(TAG, "panel io delete failed");
            return err;
        }
    }
    return ESP_OK;
}


static esp_err_t deinit_spi_bus(void){
    if(!spi_bus_initialized){
        return ESP_OK;
    }

    esp_err_t err = spi_bus_free(LCD_HOST);
    if(err != ESP_OK){
        ESP_LOGE(TAG, "spi bus deinit failed: %s", esp_err_to_name(err));
        return err;
    }
    spi_bus_initialized = false;
    return ESP_OK;
}


esp_err_t deinit_lcd_panel(void){
    esp_err_t err;

    err = uninstall_lcd_panel();
    if(err != ESP_OK){
        return err;
    }

    return deinit_spi_bus();
}



esp_err_t init_lcd_panel(void){
    if(io_handle != NULL || panel_handle != NULL || spi_bus_initialized) return ESP_ERR_INVALID_STATE;

    esp_err_t err = init_spi_bus();
    if(err != ESP_OK) {
        ESP_LOGE(TAG, "init_spi_bus failed");
        return err;
    }

    err = install_panel_io();
    
    if(err != ESP_OK) {
        ESP_LOGE(TAG, "install_panel_io failed");
        goto cleanup;
    }

    err = install_lcd_panel();
    if(err != ESP_OK) {
        ESP_LOGE(TAG, "install_lcd_panel failed");
        goto cleanup;
    }
    return ESP_OK;

cleanup:
    {
        esp_err_t deinit_err;
        deinit_err = deinit_lcd_panel();
        if(deinit_err != ESP_OK){
            ESP_LOGE(TAG, "lcd panel deinit failed: %s", esp_err_to_name(deinit_err));
        }
        return err;
    }
}