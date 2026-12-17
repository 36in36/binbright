/* Wi-Fi and the internet clock. See binbright_net.h. */
#include "binbright_net.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"

static const char *TAG = "binbright_net";

/* US Eastern, with the summer-time switch dates. */
#define TIMEZONE "EST5EDT,M3.2.0,M11.1.0"

static char s_wifi_name[33];
static char s_wifi_password[65];
static volatile bool s_wifi_joined;
static volatile bool s_hold_reconnect;      /* a scan is using the radio */

/* ---- clock ---- */

bool binbright_net_time_valid(void)
{
    /* Before the first sync the clock reads 1970. */
    return time(NULL) > 1704067200;
}

static void start_time_sync(void)
{
    static bool started;
    if (started) return;
    started = true;
    esp_sntp_config_t cfg = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    esp_err_t err = esp_netif_sntp_init(&cfg);
    if (err != ESP_OK) ESP_LOGE(TAG, "Clock sync setup failed: %s", esp_err_to_name(err));
}

/* ---- the saved network ---- */

static void load_wifi_choice(void)
{
    nvs_handle_t h;
    if (nvs_open("bb_wifi", NVS_READONLY, &h) != ESP_OK) return;
    size_t n = sizeof(s_wifi_name);
    if (nvs_get_str(h, "ssid", s_wifi_name, &n) != ESP_OK) s_wifi_name[0] = '\0';
    n = sizeof(s_wifi_password);
    if (nvs_get_str(h, "pass", s_wifi_password, &n) != ESP_OK) s_wifi_password[0] = '\0';
    nvs_close(h);
    if (s_wifi_name[0]) ESP_LOGI(TAG, "Saved Wi-Fi network: %s", s_wifi_name);
}

const char *binbright_net_wifi_name(void) { return s_wifi_name; }
bool binbright_net_wifi_joined(void) { return s_wifi_joined; }

esp_err_t binbright_net_save_wifi(const char *name, const char *password)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open("bb_wifi", NVS_READWRITE, &h);
    if (err != ESP_OK) return err;
    err = nvs_set_str(h, "ssid", name);
    if (err == ESP_OK) err = nvs_set_str(h, "pass", password ? password : "");
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    if (err != ESP_OK) ESP_LOGE(TAG, "Could not save the Wi-Fi choice: %s", esp_err_to_name(err));
    else ESP_LOGI(TAG, "Wi-Fi choice saved: %s", name);
    return err;
}

/* ---- looking for networks ---- */

int binbright_net_scan(binbright_wifi_ap_t *out, int max)
{
    /* The radio will not scan while it keeps trying to join a network
     * that is out of range, so stop joining until the setup closes. */
    esp_err_t err = esp_wifi_scan_start(NULL, true);
    for (int attempt = 0; err != ESP_OK && attempt < 5; attempt++) {
        s_hold_reconnect = true;
        esp_wifi_disconnect();
        vTaskDelay(pdMS_TO_TICKS(700));
        err = esp_wifi_scan_start(NULL, true);
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Could not look for Wi-Fi networks: %s", esp_err_to_name(err));
        return 0;
    }

    uint16_t n = 24;
    wifi_ap_record_t *found = calloc(n, sizeof(*found));
    if (!found) return 0;
    if (esp_wifi_scan_get_ap_records(&n, found) != ESP_OK) n = 0;

    int count = 0;
    for (int i = 0; i < n && count < max; i++) {
        const char *name = (const char *)found[i].ssid;
        if (!name[0]) continue;                      /* hidden network */
        bool seen = false;
        for (int k = 0; k < count; k++) if (strcmp(out[k].name, name) == 0) seen = true;
        if (seen) continue;                          /* several access points, one name */
        strlcpy(out[count].name, name, sizeof(out[count].name));
        out[count].open = (found[i].authmode == WIFI_AUTH_OPEN);
        count++;
    }
    free(found);
    ESP_LOGI(TAG, "Found %d Wi-Fi networks", count);
    return count;
}

void binbright_net_scan_done(void)
{
    if (!s_hold_reconnect) return;
    s_hold_reconnect = false;
    if (s_wifi_name[0]) esp_wifi_connect();
}

/* ---- joining ---- */

static void wifi_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        if (s_wifi_name[0]) esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        s_wifi_joined = false;
        if (s_hold_reconnect || !s_wifi_name[0]) return;
        ESP_LOGW(TAG, "Wi-Fi lost; trying again");
        esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        s_wifi_joined = true;
        ESP_LOGI(TAG, "Wi-Fi connected");
        start_time_sync();
    }
}

esp_err_t binbright_net_start(void)
{
    setenv("TZ", TIMEZONE, 1);
    tzset();
    load_wifi_choice();
    if (!s_wifi_name[0]) ESP_LOGW(TAG, "No Wi-Fi network set yet (Settings > Wi-Fi)");

    esp_err_t err = esp_netif_init();
    if (err != ESP_OK) return err;
    err = esp_event_loop_create_default();
    if (err != ESP_OK) return err;
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    err = esp_wifi_init(&init);
    if (err != ESP_OK) return err;

    esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event, NULL);
    esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event, NULL);

    wifi_config_t wifi = { 0 };
    strlcpy((char *)wifi.sta.ssid, s_wifi_name, sizeof(wifi.sta.ssid));
    strlcpy((char *)wifi.sta.password, s_wifi_password, sizeof(wifi.sta.password));

    err = esp_wifi_set_mode(WIFI_MODE_STA);
    if (err == ESP_OK) err = esp_wifi_set_config(WIFI_IF_STA, &wifi);
    if (err == ESP_OK) err = esp_wifi_start();
    return err;
}
