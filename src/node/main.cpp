#include <Arduino.h>
#include <painlessMesh.h>
#include "config.h"
#include "mesh_controller.h"
#include "rgb_led.h"

#define RGB_LED_GPIO 8

painlessMesh mesh;


void setup() {
   Serial.begin(115200);

   rgb_led_init(RGB_LED_GPIO);


   mesh_init(&mesh);

    

    rgb_led_set_color(RGB_GREEN); // STARTED
    delay(1000);
    rgb_led_clear();
}

void loop() {
    mesh.update();
}
