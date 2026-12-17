// BinBright drum tap: the motor test, plus a wire from the touch screen.
// Rev A carrier: STEP 4, DIR 22, EN 5 (EN active low).
//
// Commands, one per line, from the USB serial monitor OR from the screen:
//   d <turns>   turn the DRUM (4 motor turns per drum turn, because of the 20:80 gears), then let go
//   r <revs>    turn the MOTOR
//   p <pulses>  raw pulses (1600 = one motor turn on this driver)
//   s <us>      gap between pulses (bigger = slower and stronger)
//   x           let the motor go limp
//   f <0-100>   fan speed in percent (answers "fan <pct>"); "f" alone also says the rpm
// After every move it answers "done" on both lines, so the screen knows it can show the button again.
//
// Screen wire (UART2): screen TX (47) -> GPIO33 (RX here), GPIO27 (TX here) -> screen RX (48), GND -> GND.
// Not 16/17: on rev A those are jumpered to the motor driver, which looped the screen back on itself.
//
// Fan: Noctua NF-A4x10 PWM, 12 V. Blue (PWM, 25 kHz, 3.3 V is fine) -> GPIO19,
// green (speed sensor, 2 pulses per turn, needs a pull-up) -> GPIO26, yellow +12 V, black GND.
// Every 2 s the screen gets "rpm <n> <pct>" (screen wire only, so the USB monitor stays readable).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "driver/uart.h"
#include "driver/ledc.h"
#include "freertos/semphr.h"
#include "rom/ets_sys.h"

#define STEP_PIN GPIO_NUM_4
#define DIR_PIN  GPIO_NUM_22
#define EN_PIN   GPIO_NUM_5

#define SCREEN_UART  UART_NUM_2
#define SCREEN_RX    GPIO_NUM_33
#define SCREEN_TX    GPIO_NUM_27

#define FAN_PWM_PIN   GPIO_NUM_19
#define FAN_TACH_PIN  GPIO_NUM_26
#define FAN_START_PCT 30

static const long STEPS_PER_REV = 1600;   // measured Dec 15 on this driver module
static const long GEAR_RATIO = 4;         // 80-tooth cup / 20-tooth pinion
static unsigned long step_us = 2000;      // one drum turn = 6400 pulses x 2 ms = about 13 s

// The fan task talks to the screen too; the lock keeps two lines from mixing.
static SemaphoreHandle_t screen_lock;

static void to_screen(const char *s)
{
    xSemaphoreTake(screen_lock, portMAX_DELAY);
    uart_write_bytes(SCREEN_UART, s, strlen(s));
    uart_write_bytes(SCREEN_UART, "\n", 1);
    xSemaphoreGive(screen_lock);
}

static void say(const char *s)
{
    printf("%s\n", s);
    fflush(stdout);
    to_screen(s);
}

// ---- fan ----

static volatile int fan_pct;
static volatile int fan_rpm;
static volatile uint32_t tach_pulses;

static void IRAM_ATTR on_tach(void *arg) { tach_pulses++; }

static void fan_set(int pct)
{
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    fan_pct = pct;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, (uint32_t)pct * 1023 / 100);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

// Counts speed-sensor pulses each second. Runs on the second core, so it
// keeps going while the drum is turning (move() keeps the first core busy).
static void fan_task(void *arg)
{
    int tick = 0;
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        uint32_t n = tach_pulses;
        tach_pulses = 0;
        fan_rpm = (int)(n * 60 / 2);
        if (++tick % 2 == 0) {
            char msg[32];
            snprintf(msg, sizeof(msg), "rpm %d %d", fan_rpm, fan_pct);
            to_screen(msg);
        }
    }
}

static void fan_start(void)
{
    ledc_timer_config_t t = {
        .speed_mode = LEDC_LOW_SPEED_MODE, .duty_resolution = LEDC_TIMER_10_BIT,
        .timer_num = LEDC_TIMER_0, .freq_hz = 25000, .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&t));
    ledc_channel_config_t c = {
        .gpio_num = FAN_PWM_PIN, .speed_mode = LEDC_LOW_SPEED_MODE, .channel = LEDC_CHANNEL_0,
        .timer_sel = LEDC_TIMER_0, .duty = 0, .hpoint = 0,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&c));
    fan_set(FAN_START_PCT);

    gpio_config_t io = {
        .pin_bit_mask = 1ULL << FAN_TACH_PIN, .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE, .intr_type = GPIO_INTR_NEGEDGE,
    };
    ESP_ERROR_CHECK(gpio_config(&io));
    ESP_ERROR_CHECK(gpio_install_isr_service(0));
    ESP_ERROR_CHECK(gpio_isr_handler_add(FAN_TACH_PIN, on_tach, NULL));
    xTaskCreatePinnedToCore(fan_task, "fan", 3072, NULL, 5, NULL, 1);
}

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
}

static void handle_line(char *line)
{
    while (*line && isspace((unsigned char)*line)) line++;
    size_t len = strlen(line);
    while (len && isspace((unsigned char)line[len - 1])) line[--len] = 0;
    if (len == 0) return;
    char cmd = line[0];
    float val = strtof(line + 1, NULL);
    if (cmd == 'd') {
        if (val == 0) val = 1;
        say("turning");
        move((long)(val * GEAR_RATIO * STEPS_PER_REV));
        gpio_set_level(EN_PIN, 1);          // let go so the motor stays cool between turns
        say("done");
    }
    else if (cmd == 'r') { move((long)(val * STEPS_PER_REV)); say("done"); }
    else if (cmd == 'p') { move((long)val); say("done"); }
    else if (cmd == 's' && val >= 200) { step_us = (unsigned long)val; printf("Pulse gap now %lu us\n", step_us); }
    else if (cmd == 'x') { gpio_set_level(EN_PIN, 1); say("off"); }
    else if (cmd == 'f') {
        char msg[32];
        if (line[1] != 0) {
            fan_set((int)val);
            snprintf(msg, sizeof(msg), "fan %d", fan_pct);
        } else {
            snprintf(msg, sizeof(msg), "rpm %d %d", fan_rpm, fan_pct);   // "f" alone: how fast now
        }
        say(msg);
    }
    else if (cmd == '?') say("hello");      // the screen asks this at start-up to check the wire
    else printf("Huh? Try: d 1, r 1, p 1600, s 2000, x, f 50\n");
    fflush(stdout);
}

typedef struct { uart_port_t port; char buf[64]; size_t pos; } line_reader_t;

static void poll(line_reader_t *r)
{
    uint8_t c;
    while (uart_read_bytes(r->port, &c, 1, 0) == 1) {
        if (c == '\n' || c == '\r') {
            r->buf[r->pos] = 0;
            handle_line(r->buf);
            r->pos = 0;
        } else if (r->pos < sizeof(r->buf) - 1) {
            r->buf[r->pos++] = (char)c;
        }
    }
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
    uart_config_t cfg = {
        .baud_rate = 115200, .data_bits = UART_DATA_8_BITS, .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1, .flow_ctrl = UART_HW_FLOWCTRL_DISABLE, .source_clk = UART_SCLK_DEFAULT,
    };
    ESP_ERROR_CHECK(uart_driver_install(SCREEN_UART, 256, 256, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(SCREEN_UART, &cfg));
    ESP_ERROR_CHECK(uart_set_pin(SCREEN_UART, SCREEN_TX, SCREEN_RX, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
    // Without a screen plugged in, the RX pin floats; a pull-up stops it reading noise as commands.
    gpio_pullup_en(SCREEN_RX);

    screen_lock = xSemaphoreCreateMutex();
    fan_start();

    vTaskDelay(pdMS_TO_TICKS(500));
    printf("\nBinBright drum tap. Commands: d <drum turns>, r <motor revs>, p <pulses>, s <us>, x, f <fan %%>\n");
    say("ready");

    line_reader_t usb = { .port = UART_NUM_0 }, screen = { .port = SCREEN_UART };
    while (1) {
        poll(&usb);
        poll(&screen);
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
