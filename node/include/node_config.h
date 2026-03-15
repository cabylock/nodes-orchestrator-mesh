#pragma once

#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "esp_err.h"

/* ======================== CONFIG STRUCT ======================== */
typedef struct
{
    char node_name[32]; /* name of this node, e.g. "node1"     */
    char mesh_name[32]; /* shared mesh network name            */
    char mesh_pass[64]; /* shared mesh AP password             */
} node_config_t;

/* GPIO 9 = BOOT button on ESP32-C6 DevKit, active LOW */
#define SETUP_MODE_GPIO GPIO_NUM_9

/* Event bits (shared between main, web_provision, mesh_handler) */
#define CONFIG_DONE_BIT BIT0
#define WIFI_CONNECTED_BIT BIT1
#define PARENT_CONNECTED_BIT BIT2

/* NVS namespace */
#define NODE_NVS_NAMESPACE "node_cfg"

/* NVS helpers */
esp_err_t node_config_save_nvs(const node_config_t *cfg);
esp_err_t node_config_load_nvs(node_config_t *cfg);
esp_err_t node_config_erase_nvs(void);
bool node_config_is_provisioned(void);

/* Shared globals (defined in main.c) */
extern node_config_t g_config;
extern EventGroupHandle_t s_event_group;
