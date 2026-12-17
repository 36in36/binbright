// BinBright motor test, ESP-IDF port of binbright/motor_test/motor_test.ino.
// Rev A carrier: STEP 4, DIR 22, EN 5 (EN active low). Serial 115200, one
// command per line: p <pulses>, r <revs>, s <us>, x.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "driver/uart.h"
#include "rom/ets_sys.h"

#define STEP_PIN GPIO_NUM_4
#define DIR_PIN  GPIO_NUM_22
#define EN_PIN   GPIO_NUM_5

static const long STEPS_PER_REV = 1600;
static unsigned long step_us = 2000;

static void move(long pulses)
{
    gpio_set_level(DIR_PIN, pulses >= 0 ? 1 : 0);
    long n = labs(pulses);
    gpio_set_level(EN_PIN, 0);
    vTaskDelay(pdMS_TO_TICKS(5));
    printf("Moving %ld pulses at %lu us...\n", pulses, step_us);
    fflush(stdout);
    for (long i = 0; i < n; i++) {
        gpio_set_level(STEP_PIN, 1);
        ets_delay_us(5);
        gpio_set_level(STEP_PIN, 0);
        ets_delay_us(step_us);
    }
    printf("Done. Motor still holding. Type x to release.\n");
}

static void handle_line(char *line)
{
    while (*line && isspace((unsigned char)*line)) line++;
    size_t len = strlen(line);
    while (len && isspace((unsigned char)line[len - 1])) line[--len] = 0;
    if (len == 0) return;
    char cmd = line[0];
    float val = strtof(line + 1, NULL);
    if (cmd == 'p') move((long)val);
    else if (cmd == 'r') move((long)(val * STEPS_PER_REV));
    else if (cmd == 's' && val >= 200) { step_us = (unsigned long)val; printf("Pulse gap now %lu us\n", step_us); }
    else if (cmd == 'x') { gpio_set_level(EN_PIN, 1); printf("Motor off\n"); }
    else printf("Huh? Try: p 1600, r 1, s 2000, x\n");
    fflush(stdout);
}

void app_main(void)
{
    // EN high first so the driver stays off while the pins come up.
    gpio_set_level(EN_PIN, 1);
    gpio_config_t io = {
        .pin_bit_mask = (1ULL << STEP_PIN) | (1ULL << DIR_PIN) | (1ULL << EN_PIN),
        .mode = GPIO_MODE_OUTPUT,
    };
    ESP_ERROR_CHECK(gpio_config(&io));
    gpio_set_level(EN_PIN, 1);
    gpio_set_level(STEP_PIN, 0);

    ESP_ERROR_CHECK(uart_driver_install(UART_NUM_0, 256, 0, 0, NULL, 0));
    vTaskDelay(pdMS_TO_TICKS(500));
    printf("\nBinBright motor test. Commands: p <pulses>, r <revs>, s <us>, x\n");
    fflush(stdout);

    char line[64];
    size_t pos = 0;
    while (1) {
        uint8_t c;
        if (uart_read_bytes(UART_NUM_0, &c, 1, pdMS_TO_TICKS(100)) != 1) continue;
        if (c == '\n' || c == '\r') {
            line[pos] = 0;
            handle_line(line);
            pos = 0;
        } else if (pos < sizeof(line) - 1) {
            line[pos++] = (char)c;
        }
    }
}
