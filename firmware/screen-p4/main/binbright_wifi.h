/* Choosing the Wi-Fi network on the screen: a list of networks in range
 * and a keyboard for the password. Opened from Settings. */
#pragma once
#include <stdbool.h>

/* Open / close the setup pages. Call with the display lock held
 * (any touch handler already has it). */
void binbright_wifi_open(void);
void binbright_wifi_close(void);

/* True while the setup pages are showing. */
bool binbright_wifi_visible(void);
