/* BinBright drum screen (Waveshare ESP32-P4 4.3-inch board).
 *
 * This file starts the board and runs the wire to the motor board.
 * Everything you see on the screen lives in ui.c; Wi-Fi and the clock in
 * binbright_net.c, the Wi-Fi setup pages in binbright_wifi.c.
 *
 * Wire (3 jumpers, both boards 3.3 V):
 *   screen GPIO47 (TX here)  -> motor board GPIO33 (its RX)
 *   screen GPIO48 (RX here)  <- motor board GPIO27 (its TX)
 *   screen GND               -- motor board GND
 * The motor board answers every command with a word on its own line:
 * "hello", "turning", "done", "off", "fan <pct>", and every 2 s "rpm <n> <pct>".
 */
#include <string.h>
#include "sdkconfig.h"
#include "bsp/esp-bsp.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"
#include "nvs_flash.h"
#include "ui.h"
#include "binbright_net.h"

static const char *TAG = "binbright";

#define LINK_UART  UART_NUM_1
#define LINK_TX    47
#define LINK_RX    48

static volatile bool link_seen;

void link_send(const char *s)
{
    uart_write_bytes(LINK_UART, s, strlen(s));
    ESP_LOGI(TAG, "to motor board: %.*s", (int)strcspn(s, "\n"), s);
}

static void link_task(void *arg)
{
    char line[64];
    size_t pos = 0;
    TickType_t last_ping = 0;
    while (1) {
        if (!link_seen && xTaskGetTickCount() - last_ping > pdMS_TO_TICKS(2000)) {
            uart_write_bytes(LINK_UART, "?\n", 2);   /* the motor board answers "hello" */
            last_ping = xTaskGetTickCount();
        }
        uint8_t c;
        if (uart_read_bytes(LINK_UART, &c, 1, pdMS_TO_TICKS(50)) != 1) continue;
        if (c != '\n' && c != '\r') {
            if (pos < sizeof(line) - 1) line[pos++] = (char)c;
            continue;
        }
        line[pos] = 0;
        pos = 0;
        if (!line[0]) continue;
        if (strncmp(line, "rpm ", 4) != 0)       /* the fan report comes every 2 s; keep the log readable */
            ESP_LOGI(TAG, "motor board: %s", line);
        link_seen = true;                  /* any answer means the wire works */
        bsp_display_lock(-1);
        ui_motor_said(line);
        bsp_display_unlock();
    }
}

static void link_start(void)
{
    uart_config_t cfg = {
        .baud_rate = 115200, .data_bits = UART_DATA_8_BITS, .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1, .flow_ctrl = UART_HW_FLOWCTRL_DISABLE, .source_clk = UART_SCLK_DEFAULT,
    };
    ESP_ERROR_CHECK(uart_driver_install(LINK_UART, 256, 256, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(LINK_UART, &cfg));
    ESP_ERROR_CHECK(uart_set_pin(LINK_UART, LINK_TX, LINK_RX, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
    xTaskCreate(link_task, "link", 4096, NULL, 5, NULL);
}

static lv_display_t *board_display_init(void)
{
    /* The glass is 480x800; a quarter turn gives 800x480 landscape,
     * same as binbright-splash-p4 and bedside-display-p4. */
    bsp_display_cfg_t cfg = {
        .lv_adapter_cfg = ESP_LV_ADAPTER_DEFAULT_CONFIG(),
        .rotation = ESP_LV_ADAPTER_ROTATE_90,
        .tear_avoid_mode = ESP_LV_ADAPTER_TEAR_AVOID_MODE_TRIPLE_PARTIAL,
        /* The adapter turns the picture but not the touch: touch still came
         * in as portrait glass points, so the button answered in the top-left
         * corner (bench, 12-17). Swap + mirror x turns it the same quarter turn. */
        .touch_flags = { .swap_xy = 1, .mirror_x = 1, .mirror_y = 0 },
    };
    lv_display_t *disp = bsp_display_start_with_config(&cfg);
    if (!disp) { ESP_LOGE("board", "Panel did not start"); return NULL; }
    ESP_LOGI("board", "Panel up: %dx%d",
             (int)lv_display_get_horizontal_resolution(disp),
             (int)lv_display_get_vertical_resolution(disp));
    return disp;
}

void app_main(void)
{
    /* Settings memory: the saved Wi-Fi network lives here. */
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    lv_display_t *disp = board_display_init();
    if (!disp) { ESP_LOGE(TAG, "No display, stopping"); return; }
    bsp_display_backlight_off();

    bsp_display_lock(-1);
    ui_start();
    bsp_display_unlock();

    link_start();
    /* Wi-Fi is optional: without it the drum still turns, only the clock is missing. */
    err = binbright_net_start();
    if (err != ESP_OK) ESP_LOGE(TAG, "Wi-Fi did not start: %s", esp_err_to_name(err));
    vTaskDelay(pdMS_TO_TICKS(100));
    bsp_display_brightness_set(100);
    ESP_LOGI(TAG, "Drum screen up");
}
