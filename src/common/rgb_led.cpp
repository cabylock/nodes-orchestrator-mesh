#include "rgb_led.h"
#include <Adafruit_NeoPixel.h>

static Adafruit_NeoPixel* pixels = nullptr;
static uint8_t rgb_pin = 0;

void rgb_led_init(uint8_t pin) {
    rgb_pin = pin;
    pixels = new Adafruit_NeoPixel(1, pin, NEO_GRB + NEO_KHZ800);
    pixels->begin();
    pixels->clear();
    pixels->show();
}

void rgb_led_set_color(uint8_t red, uint8_t green, uint8_t blue) {
    if (pixels) {
        pixels->setPixelColor(0, pixels->Color(red, green, blue));
        pixels->show();
    }
}

void rgb_led_clear(void) {
    if (pixels) {
        pixels->clear();
        pixels->show();
    }
}

void blinkLed(uint8_t r, uint8_t g, uint8_t b) {
    rgb_led_set_color(r, g, b);
    vTaskDelay(pdMS_TO_TICKS(500));
    rgb_led_clear();
}