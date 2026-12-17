/* Wi-Fi setup on the screen. Copied from the Medication Diary bedside
 * screen (bedside_wifi.c), in BinBright colours. Three pages:
 *
 *   1. the networks in range as big buttons, "Look again" and "Close"
 *   2. for a network with a password: the password as typed (shown in
 *      full, so a mistake can be seen) and a keyboard
 *   3. "Saved", then the screen restarts and joins the new network
 *
 * A restart is simpler and surer than switching networks while running;
 * the screen is back in about fifteen seconds. If the password was
 * wrong, Settings says "not connected" and the setup can be opened again.
 *
 * The pages sit on LVGL's top layer, above whatever screen is showing.
 * Looking for networks takes seconds, so it runs on a task of its own
 * and takes the display lock only to draw the result. */
#include "binbright_wifi.h"

#include <stdio.h>
#include <string.h>

#include "bsp/esp-bsp.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"

#include "binbright_net.h"

static const char *TAG = "binbright_wifi";

#define COL_BG     0xF4F1E8
#define COL_TEXT   0x3E4A40
#define COL_GREEN  0x2E7D4F
#define COL_GREY   0x9AA39C

#define W 800
#define H 480
#define MAX_FOUND 12
#define IDLE_CLOSE_MS (5 * 60 * 1000)

static lv_obj_t *s_root;
static lv_obj_t *s_page_list, *s_page_pass, *s_page_saved;
static lv_obj_t *s_status, *s_now, *s_list;
static lv_obj_t *s_pass_title, *s_pass_text;
static volatile bool s_visible;
static volatile bool s_looking;

static binbright_wifi_ap_t s_found[MAX_FOUND];
static int s_n_found;
static int s_chosen;

static void show_page(lv_obj_t *page)
{
    lv_obj_add_flag(s_page_list, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_page_pass, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_page_saved, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(page, LV_OBJ_FLAG_HIDDEN);
}

/* ---- saving the choice ---- */

static void restart_now(lv_timer_t *t)
{
    esp_restart();
}

static void use_network(const char *password)
{
    if (binbright_net_save_wifi(s_found[s_chosen].name, password) != ESP_OK) {
        lv_label_set_text(s_status, "Could not save. Try again.");
        show_page(s_page_list);
        return;
    }
    show_page(s_page_saved);
    lv_timer_t *t = lv_timer_create(restart_now, 2000, NULL);   /* time to read it */
    lv_timer_set_repeat_count(t, 1);
}

/* ---- page 1: the networks ---- */

static void network_pressed(lv_event_t *e)
{
    s_chosen = (int)(intptr_t)lv_event_get_user_data(e);
    if (s_chosen < 0 || s_chosen >= s_n_found) return;
    if (s_found[s_chosen].open) {
        use_network("");
        return;
    }
    lv_label_set_text_fmt(s_pass_title, "Password for %s", s_found[s_chosen].name);
    lv_textarea_set_text(s_pass_text, "");
    show_page(s_page_pass);
}

static void fill_list(void)
{
    lv_obj_clean(s_list);
    for (int i = 0; i < s_n_found; i++) {
        char line[64];
        snprintf(line, sizeof(line), "%s%s", s_found[i].name, s_found[i].open ? "   (no password)" : "");
        lv_obj_t *b = lv_list_add_button(s_list, LV_SYMBOL_WIFI, line);
        lv_obj_set_style_text_font(b, &lv_font_montserrat_28, 0);
        lv_obj_set_style_pad_ver(b, 16, 0);
        lv_obj_add_event_cb(b, network_pressed, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    }
    lv_label_set_text(s_status, s_n_found > 0 ? "Tap the network to use."
                                              : "No networks found. Tap Look again.");
}

static void look_task(void *arg)
{
    static binbright_wifi_ap_t found[MAX_FOUND];
    int n = binbright_net_scan(found, MAX_FOUND);
    if (bsp_display_lock(-1) == ESP_OK) {
        memcpy(s_found, found, sizeof(s_found));
        s_n_found = n;
        fill_list();
        bsp_display_unlock();
    }
    s_looking = false;
    if (!s_visible) binbright_net_scan_done();   /* closed while looking */
    vTaskDelete(NULL);
}

static void look(void)
{
    if (s_looking) return;
    s_looking = true;
    lv_obj_clean(s_list);
    lv_label_set_text(s_status, "Looking for networks...");
    if (xTaskCreate(look_task, "wifi_look", 6144, NULL, 4, NULL) != pdPASS) {
        s_looking = false;
        lv_label_set_text(s_status, "Could not look. Tap Look again.");
    }
}

static void look_pressed(lv_event_t *e) { look(); }
static void close_pressed(lv_event_t *e) { binbright_wifi_close(); }

/* ---- page 2: the password ---- */

static void connect_pressed(lv_event_t *e) { use_network(lv_textarea_get_text(s_pass_text)); }
static void back_pressed(lv_event_t *e) { show_page(s_page_list); }

/* ---- building ---- */

static lv_obj_t *make_page(void)
{
    lv_obj_t *p = lv_obj_create(s_root);
    lv_obj_remove_style_all(p);
    lv_obj_set_size(p, W, H);
    lv_obj_remove_flag(p, LV_OBJ_FLAG_SCROLLABLE);
    return p;
}

static lv_obj_t *make_text(lv_obj_t *parent, const lv_font_t *font, uint32_t colour, int x, int y)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(colour), 0);
    lv_obj_set_pos(l, x, y);
    lv_label_set_text(l, "");
    return l;
}

static lv_obj_t *make_button(lv_obj_t *parent, const char *text, uint32_t colour, lv_event_cb_t cb,
                             int x, int y, int w, int h)
{
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, h);
    lv_obj_set_style_bg_color(b, lv_color_hex(colour), 0);
    lv_obj_set_style_radius(b, 18, 0);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *l = lv_label_create(b);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(0xFFFFFF), 0);
    lv_label_set_text(l, text);
    lv_obj_center(l);
    return b;
}

static void idle_check(lv_timer_t *t)
{
    if (s_visible && lv_display_get_inactive_time(NULL) > IDLE_CLOSE_MS) {
        ESP_LOGI(TAG, "Wi-Fi setup left alone: closing");
        binbright_wifi_close();
    }
}

static void build(void)
{
    const int m = 16, bh = 70;

    s_root = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(s_root);
    lv_obj_set_size(s_root, W, H);
    lv_obj_set_style_bg_color(s_root, lv_color_hex(COL_BG), 0);
    lv_obj_set_style_bg_opa(s_root, LV_OPA_COVER, 0);
    lv_obj_remove_flag(s_root, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(s_root, LV_OBJ_FLAG_CLICKABLE);      /* nothing behind it reacts */

    /* Page 1 */
    s_page_list = make_page();
    lv_obj_t *title = make_text(s_page_list, &lv_font_montserrat_28, COL_TEXT, m, m);
    lv_label_set_text(title, "Wi-Fi setup");
    s_now = make_text(s_page_list, &lv_font_montserrat_20, COL_TEXT, 260, m + 6);
    s_status = make_text(s_page_list, &lv_font_montserrat_20, COL_GREEN, m, m + 44);

    int list_y = m + 80;
    s_list = lv_list_create(s_page_list);
    lv_obj_set_pos(s_list, m, list_y);
    lv_obj_set_size(s_list, W - 2 * m, H - list_y - bh - 2 * m);

    int bw = (W - 3 * m) / 2;
    make_button(s_page_list, LV_SYMBOL_REFRESH "  Look again", COL_GREEN, look_pressed, m, H - bh - m, bw, bh);
    make_button(s_page_list, "Close", COL_GREY, close_pressed, 2 * m + bw, H - bh - m, bw, bh);

    /* Page 2 */
    s_page_pass = make_page();
    s_pass_title = make_text(s_page_pass, &lv_font_montserrat_20, COL_TEXT, m, m);
    int side = 150, row_y = m + 34, row_h = 60;
    s_pass_text = lv_textarea_create(s_page_pass);
    lv_textarea_set_one_line(s_pass_text, true);
    lv_obj_set_style_text_font(s_pass_text, &lv_font_montserrat_28, 0);
    lv_obj_set_pos(s_pass_text, m, row_y);
    lv_obj_set_size(s_pass_text, W - 4 * m - 2 * side, row_h);
    make_button(s_page_pass, "Connect", COL_GREEN, connect_pressed, W - 2 * m - 2 * side, row_y, side, row_h);
    make_button(s_page_pass, "Back", COL_GREY, back_pressed, W - m - side, row_y, side, row_h);

    int kb_y = row_y + row_h + m;
    lv_obj_t *kb = lv_keyboard_create(s_page_pass);
    lv_obj_set_pos(kb, 0, kb_y);
    lv_obj_set_size(kb, W, H - kb_y);
    lv_obj_set_style_text_font(kb, &lv_font_montserrat_28, 0);
    lv_keyboard_set_textarea(kb, s_pass_text);
    lv_obj_add_event_cb(kb, connect_pressed, LV_EVENT_READY, NULL);    /* the tick key */
    lv_obj_add_event_cb(kb, back_pressed, LV_EVENT_CANCEL, NULL);

    /* Page 3 */
    s_page_saved = make_page();
    lv_obj_t *saved = make_text(s_page_saved, &lv_font_montserrat_28, COL_TEXT, 0, 0);
    lv_obj_set_style_text_align(saved, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(saved, "Saved.\nThe screen is restarting.");
    lv_obj_center(saved);

    lv_timer_create(idle_check, 5000, NULL);
}

/* ---- opening and closing ---- */

void binbright_wifi_open(void)
{
    if (!s_root) build();
    const char *name = binbright_net_wifi_name();
    if (!name[0]) lv_label_set_text(s_now, "Now: no network chosen");
    else lv_label_set_text_fmt(s_now, "Now: %s (%s)", name,
                               binbright_net_wifi_joined() ? "connected" : "not connected");
    show_page(s_page_list);
    lv_obj_remove_flag(s_root, LV_OBJ_FLAG_HIDDEN);
    s_visible = true;
    ESP_LOGI(TAG, "Wi-Fi setup opened");
    look();
}

void binbright_wifi_close(void)
{
    if (!s_root || !s_visible) return;
    lv_obj_add_flag(s_root, LV_OBJ_FLAG_HIDDEN);
    s_visible = false;
    if (!s_looking) binbright_net_scan_done();
    ESP_LOGI(TAG, "Wi-Fi setup closed");
}

bool binbright_wifi_visible(void)
{
    return s_visible;
}
