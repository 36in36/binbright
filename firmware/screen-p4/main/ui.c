/* BinBright screens.
 *
 *   HOME      big logo; tap anywhere to open the menu
 *   MENU      four tiles: Mix now, Turn log, Sensors, Settings
 *   MIX NOW   one button that turns the drum twice
 *   TURN LOG  the last five mixes
 *   SENSORS   temperature, moisture, CO2 (not fitted yet), fan speed with - and +
 *   SETTINGS  Wi-Fi (opens binbright_wifi.c), auto mix, version, clock
 *
 * Each screen is one show_...() function that builds the screen from
 * nothing. Moving to another screen throws the old one away, so a screen
 * only keeps pointers to its own parts while it is showing.
 * After a minute with no touch, any screen goes back to HOME. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "lvgl.h"
#include "ui.h"
#include "binbright_net.h"
#include "binbright_wifi.h"

static const char *TAG = "ui";

/* Colours: the green matches the leaf in the logo. */
#define COL_BG     0xF4F1E8
#define COL_TEXT   0x3E4A40
#define COL_GREEN  0x2E7D4F
#define COL_GREY   0x9AA39C
#define COL_WHITE  0xFFFFFF

#define MIX_TURNS        2
#define MIX_TIME_MS      26000   /* one drum turn takes about 13 s */
#define MIX_TIMEOUT_MS   40000   /* no "done" by then: something is wrong */
#define IDLE_HOME_MS     60000   /* no touch for a minute: back to HOME */
#define LOG_SIZE         5

extern const lv_image_dsc_t logo_img;

/* ---------- what the screen remembers (kept in RAM until a power-off) ---------- */

typedef struct {
    int64_t when_us;    /* esp_timer time when the mix finished */
    int turns;
    bool ok;            /* false = the motor board never said "done" */
} mix_record_t;

static mix_record_t mix_log[LOG_SIZE];   /* mix_log[0] is the newest */
static int mix_log_count;

static bool link_ok;          /* has the motor board ever answered? */
static bool mixing;           /* a mix was sent and has not finished */
static int64_t mix_started_us;
static lv_timer_t *mix_timeout_timer;

/* The fan, as the motor board last reported it (-1 = not heard yet). */
static int fan_pct = -1, fan_rpm = -1;
static int64_t fan_stopped_since_us;   /* when it last read 0 rpm while switched on */

/* ---------- which screen is showing, and its parts ---------- */

typedef enum { SCR_HOME, SCR_MENU, SCR_MIX, SCR_LOG, SCR_SENSORS, SCR_SETTINGS } screen_id_t;
static screen_id_t current = SCR_HOME;

static lv_obj_t *home_status;                         /* HOME */
static lv_obj_t *settings_wifi;                       /* SETTINGS */
static lv_obj_t *sensors_fan;                         /* SENSORS */
static lv_obj_t *clock_time, *clock_date;             /* HOME and MENU, top-right */
static lv_obj_t *mix_btn, *mix_btn_label, *mix_bar, *mix_text;   /* MIX NOW */

static void show_home(void);
static void show_menu(void);
static void show_mix(void);
static void show_log(void);
static void show_sensors(void);
static void show_settings(void);

/* ---------- small helpers ---------- */

/* Makes a new empty screen in the BinBright colours. */
static lv_obj_t *new_screen(screen_id_t id)
{
    current = id;
    home_status = NULL;
    settings_wifi = NULL;
    sensors_fan = NULL;
    clock_time = clock_date = NULL;
    mix_btn = mix_btn_label = mix_bar = mix_text = NULL;

    lv_obj_t *scr = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr, lv_color_hex(COL_BG), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    return scr;
}

/* Puts the new screen up and throws the old one away. */
static void put_up(lv_obj_t *scr)
{
    lv_screen_load_anim(scr, LV_SCR_LOAD_ANIM_NONE, 0, 0, true);
}

static lv_obj_t *add_label(lv_obj_t *parent, const lv_font_t *font, const char *text)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(COL_TEXT), 0);
    lv_label_set_text(l, text);
    return l;
}

/* A green button with white writing. */
static lv_obj_t *add_button(lv_obj_t *parent, int w, int h, const lv_font_t *font,
                            const char *text, lv_event_cb_t on_click)
{
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_set_size(b, w, h);
    lv_obj_set_style_radius(b, 24, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(COL_GREEN), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(COL_GREY), LV_STATE_DISABLED);
    lv_obj_add_event_cb(b, on_click, LV_EVENT_CLICKED, NULL);
    lv_obj_t *l = lv_label_create(b);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(COL_WHITE), 0);
    lv_label_set_text(l, text);
    lv_obj_center(l);
    return b;
}

static void go_menu(lv_event_t *e) { show_menu(); }
static void go_home(lv_event_t *e) { show_home(); }

/* The "< Back" button in the top-left corner, and the page title. */
static void add_back_and_title(lv_obj_t *scr, const char *title, lv_event_cb_t back_to)
{
    lv_obj_t *b = add_button(scr, 150, 64, &lv_font_montserrat_20, LV_SYMBOL_LEFT "  Back", back_to);
    lv_obj_align(b, LV_ALIGN_TOP_LEFT, 20, 16);
    lv_obj_t *t = add_label(scr, &lv_font_montserrat_28, title);
    lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 32);
}

/* When something happened. Once the clock has been set from the internet:
 * "10:42" (today) or "Dec 16 10:42". Before that: "just now", "12 min ago",
 * "3 h 5 min ago". The log only keeps "seconds since power-on", so the real
 * time is worked out backwards from the clock: that also works for mixes
 * done before the clock was set. */
static void ago_text(int64_t when_us, char *out, size_t n)
{
    if (binbright_net_time_valid()) {
        time_t now = time(NULL);
        time_t when = now - (time_t)((esp_timer_get_time() - when_us) / 1000000LL);
        struct tm t_now, t_when;
        localtime_r(&now, &t_now);
        localtime_r(&when, &t_when);
        bool today = t_now.tm_yday == t_when.tm_yday && t_now.tm_year == t_when.tm_year;
        strftime(out, n, today ? "%H:%M" : "%b %d %H:%M", &t_when);
        return;
    }
    int mins = (int)((esp_timer_get_time() - when_us) / 60000000LL);
    if (mins < 1) snprintf(out, n, "just now");
    else if (mins < 60) snprintf(out, n, "%d min ago", mins);
    else snprintf(out, n, "%d h %d min ago", mins / 60, mins % 60);
}

/* The clock in the top-right corner: "1:12 PM" and, on HOME, the date
 * under it. Hidden until the clock has been set from the internet. */
static void update_clock(void)
{
    if (!clock_time) return;
    if (!binbright_net_time_valid()) {
        lv_obj_add_flag(clock_time, LV_OBJ_FLAG_HIDDEN);
        if (clock_date) lv_obj_add_flag(clock_date, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    char buf[32];
    strftime(buf, sizeof(buf), "%I:%M %p", &tm);
    lv_label_set_text(clock_time, buf[0] == '0' ? buf + 1 : buf);   /* "01:12" -> "1:12" */
    lv_obj_remove_flag(clock_time, LV_OBJ_FLAG_HIDDEN);
    if (clock_date) {
        strftime(buf, sizeof(buf), "%a %b %d", &tm);
        lv_label_set_text(clock_date, buf);
        lv_obj_remove_flag(clock_date, LV_OBJ_FLAG_HIDDEN);
    }
}

static void add_clock(lv_obj_t *scr, bool with_date)
{
    clock_time = add_label(scr, &lv_font_montserrat_28, "");
    lv_obj_align(clock_time, LV_ALIGN_TOP_RIGHT, -24, 20);
    if (with_date) {
        clock_date = add_label(scr, &lv_font_montserrat_20, "");
        lv_obj_align(clock_date, LV_ALIGN_TOP_RIGHT, -24, 56);
    }
    update_clock();
}

static void add_to_log(bool ok)
{
    memmove(&mix_log[1], &mix_log[0], sizeof(mix_log[0]) * (LOG_SIZE - 1));
    mix_log[0] = (mix_record_t){ .when_us = esp_timer_get_time(), .turns = MIX_TURNS, .ok = ok };
    if (mix_log_count < LOG_SIZE) mix_log_count++;
    ESP_LOGI(TAG, "mix logged: %s", ok ? "OK" : "no answer");
}

/* ---------- HOME ---------- */

static void update_home_status(void)
{
    if (!home_status) return;
    char last[40] = "never";
    if (mix_log_count) ago_text(mix_log[0].when_us, last, sizeof(last));
    char fan[40] = "";
    if (fan_rpm >= 0) snprintf(fan, sizeof(fan), "   |   Fan %d rpm", fan_rpm);
    lv_label_set_text_fmt(home_status, "%s   |   Last mix: %s%s",
                          link_ok ? "Motor board connected" : "Looking for the motor board...",
                          mixing ? "mixing now" : last, fan);
}

static void show_home(void)
{
    lv_obj_t *scr = new_screen(SCR_HOME);
    lv_obj_add_flag(scr, LV_OBJ_FLAG_CLICKABLE);         /* tap anywhere */
    lv_obj_add_event_cb(scr, go_menu, LV_EVENT_CLICKED, NULL);

    lv_obj_t *logo = lv_image_create(scr);
    lv_image_set_src(logo, &logo_img);
    lv_image_set_scale(logo, 320);                        /* 256 = 100%; 400x256 -> 500x320, leaves room for the clock */
    lv_obj_align(logo, LV_ALIGN_CENTER, 0, -10);

    add_clock(scr, true);
    home_status = add_label(scr, &lv_font_montserrat_20, "");
    lv_obj_align(home_status, LV_ALIGN_BOTTOM_MID, 0, -18);
    update_home_status();
    put_up(scr);
}

/* ---------- MENU ---------- */

static void go_mix(lv_event_t *e) { show_mix(); }
static void go_log(lv_event_t *e) { show_log(); }
static void go_sensors(lv_event_t *e) { show_sensors(); }
static void go_settings(lv_event_t *e) { show_settings(); }

static void show_menu(void)
{
    lv_obj_t *scr = new_screen(SCR_MENU);

    lv_obj_t *home = add_button(scr, 150, 64, &lv_font_montserrat_20, LV_SYMBOL_HOME "  Home", go_home);
    lv_obj_align(home, LV_ALIGN_TOP_LEFT, 20, 16);
    lv_obj_t *t = add_label(scr, &lv_font_montserrat_28, "BinBright");
    lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 32);
    add_clock(scr, false);

    /* 2 x 2 tiles, 360 x 170 each, 20 apart */
    struct { const char *text; lv_event_cb_t cb; int col, row; } tiles[] = {
        { "Mix now",  go_mix,      0, 0 },
        { "Turn log", go_log,      1, 0 },
        { "Sensors",  go_sensors,  0, 1 },
        { "Settings", go_settings, 1, 1 },
    };
    for (int i = 0; i < 4; i++) {
        lv_obj_t *b = add_button(scr, 360, 170, &lv_font_montserrat_28, tiles[i].text, tiles[i].cb);
        lv_obj_set_pos(b, 30 + tiles[i].col * 380, 100 + tiles[i].row * 190);
    }
    put_up(scr);
}

/* ---------- MIX NOW ---------- */

static void update_mix_screen(void)
{
    if (!mix_btn) return;
    if (mixing) {
        lv_obj_add_state(mix_btn, LV_STATE_DISABLED);
        lv_label_set_text(mix_btn_label, "Mixing...");
    } else {
        lv_obj_remove_state(mix_btn, LV_STATE_DISABLED);
        lv_label_set_text_fmt(mix_btn_label, "Mix (%d turns)", MIX_TURNS);
    }
}

/* Finishes a mix: ok = the motor board said "done". */
static void mix_finished(bool ok)
{
    if (!mixing) return;
    mixing = false;
    lv_timer_pause(mix_timeout_timer);
    add_to_log(ok);
    update_mix_screen();
    update_home_status();
    if (mix_bar) lv_bar_set_value(mix_bar, ok ? 100 : 0, LV_ANIM_OFF);
    if (mix_text) lv_label_set_text(mix_text, ok ? "Done! The drum turned twice."
                                                 : "No answer from the motor board.\n"
                                                   "Check the 3 wires and its 12 V power.");
}

static void on_mix_timeout(lv_timer_t *t) { mix_finished(false); }

static void on_mix_tap(lv_event_t *e)
{
    if (mixing) return;
    char cmd[16];
    snprintf(cmd, sizeof(cmd), "d %d\n", MIX_TURNS);
    link_send(cmd);
    mixing = true;
    mix_started_us = esp_timer_get_time();
    lv_timer_reset(mix_timeout_timer);
    lv_timer_resume(mix_timeout_timer);
    update_mix_screen();
    lv_bar_set_value(mix_bar, 0, LV_ANIM_OFF);
    lv_label_set_text(mix_text, "Mixing... (about 26 seconds)");
}

static void show_mix(void)
{
    lv_obj_t *scr = new_screen(SCR_MIX);
    add_back_and_title(scr, "Mix now", go_menu);

    mix_btn = add_button(scr, 420, 150, &lv_font_montserrat_28, "", on_mix_tap);
    mix_btn_label = lv_obj_get_child(mix_btn, 0);
    lv_obj_align(mix_btn, LV_ALIGN_CENTER, 0, -20);

    mix_bar = lv_bar_create(scr);
    lv_obj_set_size(mix_bar, 420, 24);
    lv_obj_set_style_bg_color(mix_bar, lv_color_hex(COL_GREY), LV_PART_MAIN);
    lv_obj_set_style_bg_color(mix_bar, lv_color_hex(COL_GREEN), LV_PART_INDICATOR);
    lv_bar_set_range(mix_bar, 0, 100);
    lv_obj_align_to(mix_bar, mix_btn, LV_ALIGN_OUT_BOTTOM_MID, 0, 24);

    mix_text = add_label(scr, &lv_font_montserrat_20, link_ok ? "Tap to turn the drum twice."
                                                              : "Looking for the motor board...");
    lv_obj_set_style_text_align(mix_text, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align_to(mix_text, mix_bar, LV_ALIGN_OUT_BOTTOM_MID, 0, 20);

    update_mix_screen();
    if (mixing) lv_label_set_text(mix_text, "Mixing...");
    put_up(scr);
}

/* ---------- TURN LOG ---------- */

static void show_log(void)
{
    lv_obj_t *scr = new_screen(SCR_LOG);
    add_back_and_title(scr, "Turn log", go_menu);

    if (mix_log_count == 0) {
        lv_obj_t *l = add_label(scr, &lv_font_montserrat_28, "No mixes yet.");
        lv_obj_align(l, LV_ALIGN_CENTER, 0, 0);
    }
    for (int i = 0; i < mix_log_count; i++) {
        char ago[40];
        ago_text(mix_log[i].when_us, ago, sizeof(ago));
        lv_obj_t *l = add_label(scr, &lv_font_montserrat_28, "");
        lv_label_set_text_fmt(l, "%s  -  %d turns  -  %s", ago, mix_log[i].turns,
                              mix_log[i].ok ? "OK" : "no answer");
        lv_obj_set_pos(l, 60, 110 + i * 64);
    }
    put_up(scr);
}

/* ---------- SENSORS ---------- */

/* "Fan: 30%  -  2100 rpm". The fan is switched on but not turning for
 * more than 6 s: most likely its plug or the speed-sensor wire. */
static void update_sensors_fan(void)
{
    if (!sensors_fan) return;
    if (fan_pct < 0) {
        lv_label_set_text(sensors_fan, "Fan: waiting for the motor board");
        return;
    }
    bool stuck = fan_pct > 0 && fan_rpm == 0 && fan_stopped_since_us &&
                 esp_timer_get_time() - fan_stopped_since_us > 6000000LL;
    if (stuck) lv_label_set_text_fmt(sensors_fan, "Fan: %d%%  -  0 rpm - check the fan wire", fan_pct);
    else if (fan_rpm < 0) lv_label_set_text_fmt(sensors_fan, "Fan: %d%%  -  -- rpm", fan_pct);
    else lv_label_set_text_fmt(sensors_fan, "Fan: %d%%  -  %d rpm", fan_pct, fan_rpm);
}

/* - and + change the fan by 10%. The motor board answers "fan <pct>". */
static void fan_step(int by)
{
    int pct = (fan_pct < 0 ? 30 : fan_pct) + by;
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    char cmd[16];
    snprintf(cmd, sizeof(cmd), "f %d\n", pct);
    link_send(cmd);
}

static void fan_down(lv_event_t *e) { fan_step(-10); }
static void fan_up(lv_event_t *e) { fan_step(+10); }

static void show_sensors(void)
{
    lv_obj_t *scr = new_screen(SCR_SENSORS);
    add_back_and_title(scr, "Sensors", go_menu);
    const char *names[] = { "Temperature", "Moisture", "CO2" };
    for (int i = 0; i < 3; i++) {
        lv_obj_t *n = add_label(scr, &lv_font_montserrat_28, names[i]);
        lv_obj_set_pos(n, 80, 115 + i * 70);
        lv_obj_t *v = add_label(scr, &lv_font_montserrat_28, "not fitted yet");
        lv_obj_set_style_text_color(v, lv_color_hex(COL_GREY), 0);
        lv_obj_set_pos(v, 440, 115 + i * 70);
    }

    sensors_fan = add_label(scr, &lv_font_montserrat_28, "");
    lv_obj_set_width(sensors_fan, 500);
    lv_label_set_long_mode(sensors_fan, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_pos(sensors_fan, 80, 345);
    update_sensors_fan();
    lv_obj_t *minus = add_button(scr, 90, 80, &lv_font_montserrat_28, LV_SYMBOL_MINUS, fan_down);
    lv_obj_set_pos(minus, 590, 330);
    lv_obj_t *plus = add_button(scr, 90, 80, &lv_font_montserrat_28, LV_SYMBOL_PLUS, fan_up);
    lv_obj_set_pos(plus, 690, 330);
    put_up(scr);
}

/* ---------- SETTINGS ---------- */

static void update_settings_wifi(void)
{
    if (!settings_wifi) return;
    const char *name = binbright_net_wifi_name();
    if (!name[0]) lv_label_set_text(settings_wifi, LV_SYMBOL_WIFI "  Wi-Fi: not set up - tap to choose");
    else lv_label_set_text_fmt(settings_wifi, LV_SYMBOL_WIFI "  Wi-Fi: %s - %s", name,
                               binbright_net_wifi_joined() ? "connected" : "not connected");
}

static void go_wifi(lv_event_t *e) { binbright_wifi_open(); }

static void show_settings(void)
{
    lv_obj_t *scr = new_screen(SCR_SETTINGS);
    add_back_and_title(scr, "Settings", go_menu);
    const esp_app_desc_t *app = esp_app_get_description();
    char version[96];
    snprintf(version, sizeof(version), "Version: %s  (%s %s)", app->version, app->date, app->time);

    /* Wi-Fi: a button, because tapping it opens the network list. */
    lv_obj_t *wifi = add_button(scr, 680, 80, &lv_font_montserrat_28, "", go_wifi);
    lv_obj_set_pos(wifi, 60, 115);
    settings_wifi = lv_obj_get_child(wifi, 0);
    lv_obj_set_width(settings_wifi, 640);
    lv_label_set_long_mode(settings_wifi, LV_LABEL_LONG_MODE_DOTS);
    update_settings_wifi();

    lv_obj_t *autom = add_label(scr, &lv_font_montserrat_28, "Auto mix: off (coming next)");
    lv_obj_set_pos(autom, 60, 235);
    lv_obj_t *ver = add_label(scr, &lv_font_montserrat_20, version);
    lv_obj_set_pos(ver, 60, 315);
    lv_obj_t *clock = add_label(scr, &lv_font_montserrat_20, "");
    lv_obj_set_pos(clock, 60, 355);
    if (binbright_net_time_valid()) {
        char now[40];
        time_t t = time(NULL);
        struct tm tm;
        localtime_r(&t, &tm);
        strftime(now, sizeof(now), "Clock: %a %b %d  %H:%M", &tm);
        lv_label_set_text(clock, now);
    } else {
        lv_label_set_text(clock, "Clock: not set yet (needs Wi-Fi)");
    }
    put_up(scr);
}

/* ---------- the once-a-second check ---------- */

static void on_tick(lv_timer_t *t)
{
    if (mixing && mix_bar) {
        int64_t ms = (esp_timer_get_time() - mix_started_us) / 1000;
        int pct = (int)(ms * 100 / MIX_TIME_MS);
        lv_bar_set_value(mix_bar, pct > 99 ? 99 : pct, LV_ANIM_OFF);   /* 100 only on "done" */
    }
    if (binbright_wifi_visible()) return;   /* it closes itself after 5 min */
    update_clock();
    if (current == SCR_HOME) {
        update_home_status();          /* keeps "12 min ago" up to date */
    } else if (current == SCR_SETTINGS) {
        update_settings_wifi();
    } else if (current == SCR_SENSORS) {
        update_sensors_fan();          /* the "check the fan wire" warning needs a clock */
    }
    if (current != SCR_HOME && lv_display_get_inactive_time(NULL) > IDLE_HOME_MS) {
        show_home();
    }
}

/* ---------- called from main.c ---------- */

void ui_start(void)
{
    mix_timeout_timer = lv_timer_create(on_mix_timeout, MIX_TIMEOUT_MS, NULL);
    lv_timer_pause(mix_timeout_timer);
    lv_timer_create(on_tick, 250, NULL);
    show_home();
}

void ui_motor_said(const char *word)
{
    link_ok = true;
    if (!strncmp(word, "rpm ", 4)) {             /* "rpm <n> <pct>", every 2 s */
        char *end;
        fan_rpm = (int)strtol(word + 4, &end, 10);
        fan_pct = (int)strtol(end, NULL, 10);
        if (fan_pct > 0 && fan_rpm == 0) {
            if (!fan_stopped_since_us) fan_stopped_since_us = esp_timer_get_time();
        } else {
            fan_stopped_since_us = 0;
        }
        update_sensors_fan();
        update_home_status();
        return;
    }
    if (!strncmp(word, "fan ", 4)) {             /* answer to "f <pct>" */
        fan_pct = atoi(word + 4);
        fan_stopped_since_us = 0;                /* give it time to spin up */
        update_sensors_fan();
        return;
    }
    if (!strcmp(word, "turning")) {
        if (mix_text) lv_label_set_text(mix_text, "Mixing... (about 26 seconds)");
    } else if (!strcmp(word, "done") || !strcmp(word, "off")) {
        mix_finished(true);
    }
    update_home_status();
    if (mix_text && !mixing && !strcmp(word, "hello")) {
        lv_label_set_text(mix_text, "Tap to turn the drum twice.");
    }
}
