#include "my_ili9341_lvgl.h"

#include "freertos/idf_additions.h"
#include "lcd_panel.h"
#include "lcd_touch.h"
#include "lvgl_port.h"


#include "esp_err.h"
#include "esp_lcd_touch.h"
#include "esp_lcd_types.h"
#include "esp_log.h"
#include "misc/lv_timer.h"
#include "misc/lv_types.h"
#include "lvgl.h"
#include "portmacro.h"
#include "sys/lock.h"
#include <stddef.h>
#include <stdint.h>
#include <sys/param.h>
#include <sys/unistd.h>


static const char *TAG = "my_ili9341_lvgl";

extern _lock_t lvgl_api_lock;
esp_lcd_panel_io_handle_t io_handle;
esp_lcd_panel_handle_t panel_handle;

esp_lcd_panel_io_handle_t tp_io_handle ;
esp_lcd_touch_handle_t tp;

static TaskHandle_t lvgl_port_task_handle = NULL;


esp_err_t my_ili9341_lvgl_init(lv_display_t **out_display){
    if(out_display == NULL){
        return ESP_ERR_INVALID_ARG;
    }

    if(lvgl_port_task_handle != NULL){
        return ESP_ERR_INVALID_STATE;
    }

    *out_display = NULL;

    esp_err_t err = init_lcd_panel();
    if(err != ESP_OK){
        ESP_LOGE(TAG, "init_lcd_panel failed");
        goto cleanup;
    }

    io_handle = get_lcd_panel_io_handle();
    panel_handle = get_lcd_panel_handle();

    err = lcd_touch_install();
    if(err != ESP_OK){
        ESP_LOGE(TAG, "lcd_touch_install failed: %s", esp_err_to_name(err));
        goto cleanup;
    }

    tp_io_handle = get_tp_io_handle();
    tp = get_tp();

    err = init_lvgl(out_display);
    if(err != ESP_OK){
        ESP_LOGE(TAG, "init_lvgl failed");
        goto cleanup;
    }

    err = register_lvgl_touch(*out_display);
    if(err != ESP_OK){
        ESP_LOGE(TAG, "register_lvgl_touch failed: %s", esp_err_to_name(err));
        goto cleanup;
    }

    BaseType_t res = xTaskCreate(
        lvgl_port_task,
        "lvgl_port_task",
        8192,
        NULL,
        2,
        &lvgl_port_task_handle
    );
    if(res != pdPASS){
        ESP_LOGE(TAG, "lvgl_port_task cration failed");
        err = ESP_ERR_NO_MEM;
        goto cleanup;
    }
    
    return ESP_OK;

cleanup:
    {
        esp_err_t inner_err;
        inner_err = my_ili9341_lvgl_deinit(out_display);
        if(inner_err != ESP_OK){
            ESP_LOGE(TAG, "my_ili9341_lvgl_deinit failed: %s", esp_err_to_name(inner_err));
        }
        return err;
    }
}


esp_err_t my_ili9341_lvgl_deinit(lv_display_t **out_display){
    if(out_display == NULL){
        return ESP_ERR_INVALID_ARG;
    }

    esp_err_t err;

    _lock_acquire(&lvgl_api_lock);

    if(lvgl_port_task_handle != NULL){
        vTaskDelete(lvgl_port_task_handle);
        lvgl_port_task_handle = NULL;
    }

    err = deinit_lvgl(out_display);
    if(err != ESP_OK){
        goto exit;
    }

    err = lcd_touch_uninstall();
    if(err != ESP_OK){
        goto exit;
    }

    tp = NULL;
    tp_io_handle = NULL;

    err = deinit_lcd_panel();
    if(err != ESP_OK){
        goto exit;
    }

exit:
    _lock_release(&lvgl_api_lock);
    return err;
}