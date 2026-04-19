#include <Arduino.h>
#include <painlessMesh.h>
#include "config.h"
#include "mesh_controller.h"
#include "rgb_led.h"
#include "mqtt_controller.h"

#define RGB_LED_GPIO 48

painlessMesh mesh;

void setup() {
    Serial.begin(115200);

    rgb_led_init(RGB_LED_GPIO);
    



    mqtt_init();
    mesh_init(&mesh);


    rgb_led_set_color(RGB_GREEN);
    delay(1000);
    rgb_led_clear();
}

void loop() {
    mesh.update();
    mqtt_loop();
}
