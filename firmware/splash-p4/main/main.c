/* BinBright boot splash test on the Waveshare ESP32-P4 4.3-inch board:
 * the logo, centred, fading in, with one short line under it. Nothing
 * else runs. To change the logo, rerun tools/make_logo.py; this file
 * does not need to change. */
#include "sdkconfig.h"
#include "bsp/esp-bsp.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"

static const char *TAG = "binbright";

extern const lv_image_dsc_t logo_img;
extern const int logo_img_has_alpha;

/* White when the logo keeps its white box; a soft cream when its
 * background was made see-through (same as preview/splash_preview.png). */
#define SPLASH_BG_WHITE 0xFFFFFF
#define SPLASH_BG_CLEAR 0xF4F1E8
#define SPLASH_TEXT     0x5A6B5E

static lv_display_t *board_display_init(void)
{
    /* The glass is 480x800; a quarter turn gives the 800x480 landscape
     * picture. Rotation and tear mode are the ones bedside-display-p4
     * uses on this board. */
    bsp_display_cfg_t cfg = {
        .lv_adapter_cfg = ESP_LV_ADAPTER_DEFAULT_CONFIG(),
        .rotation = ESP_LV_ADAPTER_ROTATE_90,
        .tear_avoid_mode = ESP_LV_ADAPTER_TEAR_AVOID_MODE_TRIPLE_PARTIAL,
    };
    lv_display_t *disp = bsp_display_start_with_config(&cfg);
    if (!disp) {
        ESP_LOGE("board", "Panel did not start");
        return NULL;
    }
    ESP_LOGI("board", "Panel up: %dx%d",
             (int)lv_display_get_horizontal_resolution(disp),
             (int)lv_display_get_vertical_resolution(disp));
    return disp;
}

void app_main(void)
{
    lv_display_t *disp = board_display_init();
    if (!disp) {
        ESP_LOGE(TAG, "No display, stopping");
        return;
    }
    /* Keep the panel dark until the first frame is drawn. */
    bsp_display_backlight_off();

    bsp_display_lock(-1);
    lv_obj_t *scr = lv_screen_active();
    lv_obj_set_style_bg_color(scr, lv_color_hex(logo_img_has_alpha ? SPLASH_BG_CLEAR : SPLASH_BG_WHITE), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    const char *text = CONFIG_BINBRIGHT_SPLASH_TEXT;
    const int has_text = text[0] != '\0';

    lv_obj_t *logo = lv_image_create(scr);
    lv_image_set_src(logo, &logo_img);
    lv_obj_align(logo, LV_ALIGN_CENTER, 0, has_text ? -24 : 0);
    lv_obj_fade_in(logo, 800, 200);

    if (has_text) {
        lv_obj_t *label = lv_label_create(scr);
        lv_label_set_text(label, text);
        lv_obj_set_style_text_font(label, &lv_font_montserrat_20, 0);
        lv_obj_set_style_text_color(label, lv_color_hex(SPLASH_TEXT), 0);
        lv_obj_align_to(label, logo, LV_ALIGN_OUT_BOTTOM_MID, 0, 24);
        lv_obj_fade_in(label, 600, 900);
    }
    bsp_display_unlock();

    /* Let the first (blank) frame reach the panel before lighting it. */
    vTaskDelay(pdMS_TO_TICKS(100));
    bsp_display_brightness_set(100);
    ESP_LOGI(TAG, "Splash up: logo %dx%d", (int)logo_img.header.w, (int)logo_img.header.h);
}
