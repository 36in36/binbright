/* The BinBright screens. Every ui_ function must be called with the
 * display lock held (bsp_display_lock). */
#pragma once
#include <stdbool.h>

/* Draws the home screen. Call once at start-up. */
void ui_start(void);

/* The motor board said something ("hello", "turning", "done", "off"). */
void ui_motor_said(const char *word);

/* Sends one line to the motor board (lives in main.c). */
void link_send(const char *line);
