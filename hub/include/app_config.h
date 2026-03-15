#pragma once

#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "mqtt_client.h"
#include "esp_err.h"

/* ======================== CONFIG STRUCT ======================== */
typedef struct
{
    char wifi_ssid[32];
    char wifi_pass[64];
    char mesh_name[32]; /* Mesh network name — shared with nodes, derives mesh_id */
    char mesh_pass[64]; /* Mesh AP password — shared with nodes */
    char mqtt_broker[128];
    char mqtt_topic[64];
    char mqtt_user[64];
    char mqtt_pass[64];
    bool configured;
} app_config_t;

/* Event bits */
#define CONFIG_DONE_BIT BIT0
#define WIFI_CONNECTED_BIT BIT1

/* GPIO 0 = BOOT button on ESP32-S3 DevKit, active LOW */
#define SETUP_MODE_GPIO GPIO_NUM_0

/* NVS helpers */
esp_err_t app_config_save_nvs(const app_config_t *cfg);
esp_err_t app_config_load_nvs(app_config_t *cfg);
esp_err_t app_config_erase_nvs(void);

/* Shared globals (defined in main.c) */
extern app_config_t g_config;
extern EventGroupHandle_t s_event_group;
extern esp_mqtt_client_handle_t s_mqtt_client;
