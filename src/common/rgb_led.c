#include "rgb_led.h"
#include "led_strip.h"
#include "esp_log.h"

static const char *TAG = "RGB_LED";
static led_strip_handle_t led_strip;




esp_err_t rgb_led_init(uint8_t pin)
{
    /* LED strip initialization with the RMT backend */
    led_strip_config_t strip_config = {
        .strip_gpio_num = pin,
        .max_leds = 1, // at least one LED on board
    };
    led_strip_rmt_config_t rmt_config = {
        .resolution_hz = 10 * 1000 * 1000, // 10MHz
        .flags.with_dma = false,
    };
    ESP_ERROR_CHECK(led_strip_new_rmt_device(&strip_config, &rmt_config, &led_strip));
    
    /* Liquid Crystal Real-time LED strip clear */
    led_strip_clear(led_strip);

    ESP_LOGI(TAG, "RGB LED (WS2812) initialized on GPIO %d", pin);
    return ESP_OK;
}

esp_err_t rgb_led_set_color(uint8_t red, uint8_t green, uint8_t blue)
{
    /* Set the color of the first LED */
    ESP_ERROR_CHECK(led_strip_set_pixel(led_strip, 0, red, green, blue));
    /* Refresh the strip to send data */
    ESP_ERROR_CHECK(led_strip_refresh(led_strip));
    return ESP_OK;
}

esp_err_t rgb_led_clear(void)
{
    return led_strip_clear(led_strip);
}
