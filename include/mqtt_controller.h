#pragma once

#include <Arduino.h>

void mqtt_init();
void mqtt_loop();
void mqtt_publish(const String& topic, const String& payload);
bool mqtt_connected();
