#include "mqtt_controller.h"
#include "config.h"
#include <WiFi.h>
#include <PubSubClient.h>

static WiFiClient espClient;
static PubSubClient mqttClient(espClient);

static void mqtt_callback(char* topic, byte* payload, unsigned int length) {
    Serial.printf("MQTT Message arrived on topic: %s\n", topic);
    // TODO: Handle incoming MQTT messages
}

static void mqtt_reconnect() {
    // Check if we are connected to Wi-Fi first
    if (WiFi.status() != WL_CONNECTED) {
        return;
    }

    if (!mqttClient.connected()) {
        Serial.print("Attempting MQTT connection...");
        // Create a random client ID
        String clientId = "HubClient-";
        clientId += String(random(0xffff), HEX);
        
        // Attempt to connect
        if (mqttClient.connect(clientId.c_str(), MQTT_USER, MQTT_PASSWORD)) {
            Serial.println("connected");
            // Subscribe to relevant topics here
            mqttClient.subscribe("mesh/hub/in");
        } else {
            Serial.print("failed, rc=");
            Serial.print(mqttClient.state());
            Serial.println(" try again later");
        }
    }
}

void mqtt_init() {
    mqttClient.setServer(MQTT_SERVER, MQTT_PORT);
    mqttClient.setCallback(mqtt_callback);
}

void mqtt_loop() {
    if (WiFi.status() == WL_CONNECTED) {
        if (!mqttClient.connected()) {
            mqtt_reconnect();
        }
        mqttClient.loop();
    }
}

void mqtt_publish(const String& topic, const String& payload) {
    if (mqttClient.connected()) {
        mqttClient.publish(topic.c_str(), payload.c_str());
    }
}

bool mqtt_connected() {
    return mqttClient.connected();
}
