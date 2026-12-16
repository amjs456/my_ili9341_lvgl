/*
 * XPT2046 touch orientation test UI for:
 *   amjs456/my_ili9341_lvgl/examples/basic/main/lvgl_demo_ui.c
 * LVGL 9, 320x240 landscape.
 */
#include "lvgl.h"

#include <stdbool.h>
#include <stdint.h>

static lv_indev_t *s_indev;
static lv_obj_t *s_coord_label;
static lv_obj_t *s_marker;


static void touch_position_timer(lv_timer_t *timer)
{
    (void)timer;
    if (!s_indev) return;

    lv_point_t p;
    lv_indev_get_point(s_indev, &p);
    bool pressed = (lv_indev_get_state(s_indev) == LV_INDEV_STATE_PRESSED);

    lv_label_set_text_fmt(s_coord_label, "X:%ld  Y:%ld  %s",
                          (long)p.x, (long)p.y, pressed ? "DOWN" : "UP");

    if (pressed) {
        lv_obj_set_pos(s_marker, p.x - 5, p.y - 5);
        lv_obj_remove_flag(s_marker, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(s_marker, LV_OBJ_FLAG_HIDDEN);
    }
}

static void create_corner(lv_obj_t *parent, const char *name, int x, int y)
{
    lv_obj_t *dot = lv_obj_create(parent);
    lv_obj_set_size(dot, 12, 12);
    lv_obj_set_pos(dot, x - 6, y - 6);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(dot, lv_palette_main(LV_PALETTE_BLUE), 0);
    lv_obj_set_style_border_width(dot, 0, 0);
    lv_obj_set_style_pad_all(dot, 0, 0);
    lv_obj_remove_flag(dot, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, name);
    lv_obj_set_style_text_color(label, lv_color_black(), 0);
    /* Keep the labels inside the display on both sides. */
    lv_obj_set_pos(label, x < 160 ? x + 8 : x - 26, y - 9);
}

void example_lvgl_demo_ui(lv_display_t *disp)
{
    lv_obj_t *scr = lv_display_get_screen_active(disp);
    lv_obj_clean(scr);
    lv_obj_set_style_bg_color(scr, lv_color_white(), 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    /* The existing component registers XPT2046 as a POINTER input device. */
    for (lv_indev_t *id = lv_indev_get_next(NULL); id; id = lv_indev_get_next(id)) {
        if (lv_indev_get_type(id) == LV_INDEV_TYPE_POINTER &&
            lv_indev_get_display(id) == disp) {
            s_indev = id;
            break;
        }
    }


    lv_obj_t *title = lv_label_create(scr);
    lv_label_set_text(title, "XPT2046 TOUCH TEST (320x240)");
    lv_obj_set_style_text_color(title, lv_color_black(), 0);
    lv_obj_set_pos(title, 6, 4);

    s_coord_label = lv_label_create(scr);
    lv_label_set_text(s_coord_label, "X:---  Y:---  UP");
    lv_obj_set_style_text_color(s_coord_label, lv_palette_main(LV_PALETTE_RED), 0);
    lv_obj_set_pos(s_coord_label, 6, 26);

    lv_obj_t *hint = lv_label_create(scr);
    lv_label_set_text(hint, "Tap blue dots; red dot must follow.");
    lv_obj_set_style_text_color(hint, lv_color_black(), 0);
    lv_obj_set_pos(hint, 6, 46);

    create_corner(scr, "TL", 18, 80);
    create_corner(scr, "TR", 301, 80);
    create_corner(scr, "BL", 18, 170);
    create_corner(scr, "BR", 301, 170);

    

    /* Create last so the red marker stays visible above other widgets. */
    s_marker = lv_obj_create(scr);
    lv_obj_set_size(s_marker, 10, 10);
    lv_obj_set_style_radius(s_marker, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(s_marker, lv_palette_main(LV_PALETTE_RED), 0);
    lv_obj_set_style_border_width(s_marker, 0, 0);
    lv_obj_set_style_pad_all(s_marker, 0, 0);
    lv_obj_remove_flag(s_marker, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(s_marker, LV_OBJ_FLAG_HIDDEN);

    if (s_indev) lv_timer_create(touch_position_timer, 30, NULL);
}
