#include "my_ili9341_lvgl.h"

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
#include "sys/lock.h"
#include <stddef.h>
#include <stdint.h>
#include <sys/param.h>
#include <sys/unistd.h>


static const char *TAG = "my_ili9341_lvgl";

_lock_t lvgl_api_lock;
esp_lcd_panel_io_handle_t io_handle;
esp_lcd_panel_handle_t panel_handle;

esp_lcd_panel_io_handle_t tp_io_handle ;
esp_lcd_touch_handle_t tp;


esp_err_t my_ili9341_lvgl_init(lv_display_t **out_display){
    if(out_display == NULL){
        return ESP_ERR_INVALID_ARG;
    }

    *out_display = NULL;

    esp_err_t err = init_lcd_panel();
    if(err != ESP_OK){
        ESP_LOGE(TAG, "init_lcd_panel failed");
        return err;
    }

    io_handle = get_lcd_panel_io_handle();
    panel_handle = get_lcd_panel_handle();

    err = lcd_touch_install();
    if(err != ESP_OK){
        ESP_LOGE(TAG, "lcd_touch_install failed: %s", esp_err_to_name(err));
        return err;
    }

    tp_io_handle = get_tp_io_handle();
    tp = get_tp();

    err = init_lvgl(out_display);
    if(err != ESP_OK){
        ESP_LOGE(TAG, "init_lvgl failed");
        return err;
    }

    err = register_lvgl_touch(*out_display);
    if(err != ESP_OK){
        ESP_LOGE(TAG, "register_lvgl_touch failed: %s", esp_err_to_name(err));
        return err;
    }
    
    return ESP_OK;
}


esp_err_t my_ili9341_lvgl_deinit(lv_display_t **out_display){
    if(out_display == NULL){
        return ESP_ERR_INVALID_ARG;
    }

    esp_err_t err;

    _lock_acquire(&lvgl_api_lock);
    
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

void lvgl_port_task(void *arg){
    uint32_t time_till_next_ms = 0;
    while(1){
        _lock_acquire(&lvgl_api_lock);
        time_till_next_ms = lv_timer_handler();
        _lock_release(&lvgl_api_lock);
        time_till_next_ms = MAX(time_till_next_ms, LVGL_TASK_MIN_DELAY_MS);
        time_till_next_ms = MIN(time_till_next_ms, LVGL_TASK_MAX_DELAY_MS);
        usleep(1000 * time_till_next_ms);
    }
}