/* Wi-Fi and the internet clock for the BinBright screen.
 * Copied from the Medication Diary bedside screen (bedside_net.c), with
 * only the Wi-Fi and clock parts kept. The P4 chip has no radio of its
 * own: Wi-Fi runs on the board's ESP32-C6 helper chip. */
#pragma once
#include <stdbool.h>
#include "esp_err.h"

typedef struct {
    char name[33];
    bool open;          /* no password needed */
} binbright_wifi_ap_t;

/* Starts Wi-Fi and joins the saved network, if there is one. Call once. */
esp_err_t binbright_net_start(void);

/* The saved network ("" if none) and whether it is joined right now. */
const char *binbright_net_wifi_name(void);
bool binbright_net_wifi_joined(void);

/* True once the clock has been set from the internet. */
bool binbright_net_time_valid(void);

/* Looks for networks in range, each name once. Takes a few seconds:
 * call from a task of your own, never from the drawing task. May pause
 * joining; binbright_net_scan_done() lets it carry on. */
int binbright_net_scan(binbright_wifi_ap_t *out, int max);
void binbright_net_scan_done(void);

/* Remembers a network through power-off. Used from the next start. */
esp_err_t binbright_net_save_wifi(const char *name, const char *password);
