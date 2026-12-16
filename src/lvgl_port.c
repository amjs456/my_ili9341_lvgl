#include "lvgl_port.h"

#include "lcd_panel.h"
#include "lcd_touch.h"
#include "my_ili9341_lvgl.h"

#include "display/lv_display.h"
#include "draw/sw/lv_draw_sw_utils.h"

#include "esp_err.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_touch.h"
#include "esp_lcd_types.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "indev/lv_indev.h"
#include "misc/lv_area.h"
#include "misc/lv_color.h"
#include "misc/lv_timer.h"
#include "misc/lv_types.h"
#include "sdkconfig.h"
#include "lvgl.h"
#include <stddef.h>
#include <stdint.h>
#include <sys/param.h>
#include <sys/unistd.h>

static const char *TAG = "lvgl_port";

_lock_t lvgl_api_lock;

static lv_indev_t *touch_indev = NULL;

#define LVGL_DRAW_BUF_LINES 20
#define LVGL_TICK_PERIOD_MS 1


static esp_timer_handle_t lvgl_tick_timer = NULL;
void *buf1 = NULL;
void *buf2 = NULL;


static void my_flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map){
    esp_lcd_panel_handle_t panel_handle = lv_display_get_user_data(disp);
    int offsetx1 = area->x1;
    int offsetx2 = area->x2;
    int offsety1 = area->y1;
    int offsety2 = area->y2;

    lv_draw_sw_rgb565_swap(px_map, (offsetx2 + 1 - offsetx1) * (offsety2 + 1 - offsety1));
    esp_err_t err = esp_lcd_panel_draw_bitmap(get_lcd_panel_handle(), offsetx1,  offsety1, offsetx2 + 1, offsety2 + 1, px_map);
    if(err != ESP_OK){
        ESP_LOGE(TAG, "esp_lcd_panel_draw_bitmap failed: %s", esp_err_to_name(err));
        lv_display_flush_ready(disp);
    }
}

static void increase_lvgl_tick(void *arg){
    lv_tick_inc(LVGL_TICK_PERIOD_MS);
}

static bool notify_lvgl_flush_ready(esp_lcd_panel_io_handle_t panel_io, esp_lcd_panel_io_event_data_t *edata, void *user_ctx){
    lv_display_t *disp = (lv_display_t *)user_ctx;
    lv_display_flush_ready(disp);
    return false;
}


static esp_err_t uninstall_lvgl_tick_timer(){
    if(lvgl_tick_timer == NULL){
        return ESP_OK;
    }

    esp_err_t err;

    if(esp_timer_is_active(lvgl_tick_timer)){
        err = esp_timer_stop(lvgl_tick_timer);
        if(err != ESP_OK){
            ESP_LOGE(TAG, "timer stop failed");
            return err;
        }
    }

    if(lvgl_tick_timer != NULL){
        err = esp_timer_delete(lvgl_tick_timer);
        if(err != ESP_OK){
            ESP_LOGE(TAG, "timer delete failed");
            return err;
        }
    }
    
    lvgl_tick_timer = NULL;

    return ESP_OK;
}

static esp_err_t install_lvgl_tick_timer(lv_display_t *out_display) {
    const esp_timer_create_args_t lvgl_tick_timer_args = {
        .callback = &increase_lvgl_tick,
        .name = "lvgl_tick"
    };
    
    esp_err_t err = esp_timer_create(&lvgl_tick_timer_args, &lvgl_tick_timer);
    if(err != ESP_OK){
        ESP_LOGE(TAG, "esp_timer_create failed");
        return err;
    }

    err = esp_timer_start_periodic(lvgl_tick_timer, LVGL_TICK_PERIOD_MS * 1000);
    if(err != ESP_OK){
        ESP_LOGE(TAG, "esp_timer_start_periodic failed");
        goto cleanup;
    }

    const esp_lcd_panel_io_callbacks_t cbs = {
        .on_color_trans_done = notify_lvgl_flush_ready,
    };
    err = esp_lcd_panel_io_register_event_callbacks(get_lcd_panel_io_handle(), &cbs, out_display);
    if(err != ESP_OK){
        ESP_LOGE(TAG, "esp_lcd_panel_io_register_event_callbacks failed");
        goto cleanup;
    }
    return ESP_OK;

cleanup:
    {
        esp_err_t inner_err;
        inner_err = uninstall_lvgl_tick_timer();
        if(inner_err != ESP_OK){
            ESP_LOGE(TAG, "uninstall lvgl tick timer failed: %s", esp_err_to_name(inner_err));
        }
        return err;
    }
}

static void unregister_lvgl_touch(){
    if(touch_indev != NULL){
        lv_indev_delete(touch_indev);
        touch_indev = NULL;
    }
}

esp_err_t deinit_lvgl(lv_display_t **out_display){
    if(out_display == NULL){
        return ESP_ERR_INVALID_ARG;
    }

    if(*out_display != NULL){
        esp_err_t err;

        unregister_lvgl_touch();

        err = uninstall_lvgl_tick_timer();
        if(err != ESP_OK){
            ESP_LOGE(TAG, "uninstall lvgl tick timer failed: %s", esp_err_to_name(err));
            return err;
        }

        if(get_lcd_panel_io_handle() != NULL){
            // キューに残っている画像データの転送の完了を待つ
            err = esp_lcd_panel_io_tx_param(
                get_lcd_panel_io_handle(), 
                -1, 
                NULL, 
                0
            );
            if(err != ESP_OK){
                return err;
            }

            //コールバック関数の登録解除
            const esp_lcd_panel_io_callbacks_t cbs = {0};
            err = esp_lcd_panel_io_register_event_callbacks(
                get_lcd_panel_io_handle(), 
                &cbs,
                NULL
            );
            if(err != ESP_OK){
                return err;
            }
        }

        lv_display_delete(*out_display);
        *out_display = NULL;
        lv_deinit();
    }

    if(buf2 != NULL){
        free(buf2);
        buf2 = NULL;
    }
    if(buf1 != NULL){
        free(buf1);
        buf1 = NULL;
    }
    return ESP_OK;
}

esp_err_t init_lvgl(lv_display_t **out_display){
    esp_err_t err;
    if(out_display == NULL){
        return ESP_ERR_INVALID_ARG;
    }
    lv_init();
    *out_display = lv_display_create(CONFIG_LCD_H_RES, CONFIG_LCD_V_RES);

    if(*out_display == NULL){
        return ESP_ERR_NO_MEM;
    }
    size_t draw_buffer_sz = CONFIG_LCD_H_RES * LVGL_DRAW_BUF_LINES * sizeof(lv_color16_t);

    buf1 = spi_bus_dma_memory_alloc(LCD_HOST, draw_buffer_sz, 0);
    if(buf1 == NULL){
        err = ESP_ERR_NO_MEM;
        goto cleanup;
    }
    buf2 = spi_bus_dma_memory_alloc(LCD_HOST, draw_buffer_sz, 0);
    if(buf2 == NULL){
        err = ESP_ERR_NO_MEM;
        goto cleanup;
    }

    lv_display_set_buffers(*out_display, buf1, buf2, draw_buffer_sz, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_user_data(*out_display, get_lcd_panel_handle());
    lv_display_set_color_format(*out_display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_flush_cb(*out_display, my_flush_cb);

    err = install_lvgl_tick_timer(*out_display);
    if(err != ESP_OK){
        ESP_LOGE(TAG, "install lvgl tick timer failed");
        goto cleanup;
    }

    return ESP_OK;

cleanup:
    {
        esp_err_t inner_err;
        inner_err = deinit_lvgl(out_display);
        if(inner_err != ESP_OK){
            ESP_LOGE(TAG, "deinit lvgl failed: %s", esp_err_to_name(inner_err));
        }
        return err;
    }
}


static void my_touch_read_cb(lv_indev_t *indev, lv_indev_data_t *data){
    esp_lcd_touch_handle_t touch = lv_indev_get_user_data(indev);
    uint16_t x = 0;
    uint16_t y = 0;
    uint8_t count = 0;

    esp_err_t err = esp_lcd_touch_read_data(touch);

    if(err == ESP_OK && esp_lcd_touch_get_coordinates(touch, &x, &y, NULL, &count, 1) && count > 0){
        x = (x - 29) * 283 / 188 + 18;
        y = (y - 111) * 90 / 110 + 80;
        data->point.x = x;
        data->point.y = y;
        data->state = LV_INDEV_STATE_PRESSED;
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
    }
}

esp_err_t register_lvgl_touch(lv_display_t *display){
    if(display == NULL){
        return ESP_ERR_INVALID_ARG;
    }

    if(touch_indev != NULL){
        return ESP_ERR_INVALID_STATE;
    }

    touch_indev = lv_indev_create();
    
    if(touch_indev == NULL){
        return ESP_ERR_NO_MEM;
    }
    
    lv_indev_set_type(touch_indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_display(touch_indev, display);
    lv_indev_set_user_data(touch_indev, get_tp());
    lv_indev_set_read_cb(touch_indev, my_touch_read_cb);
    return ESP_OK;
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