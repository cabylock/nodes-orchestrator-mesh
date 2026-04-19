#pragma once
#include <stdint.h>

#define RGB_RED     255, 0, 0
#define RGB_GREEN   0, 255, 0
#define RGB_BLUE    0, 0, 255
#define RGB_YELLOW  255, 255, 0
#define RGB_CYAN    0, 255, 255
#define RGB_MAGENTA 255, 0, 255
#define RGB_WHITE   255, 255, 255
#define RGB_BLACK   0, 0, 0

void rgb_led_init(uint8_t pin);
void rgb_led_set_color(uint8_t red, uint8_t green, uint8_t blue);
void rgb_led_clear(void);
void blinkLed(uint8_t r, uint8_t g, uint8_t b);