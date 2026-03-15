#include <string.h>
#include <stdlib.h>
#include "esp_mac.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_wifi.h"
#include "esp_mesh.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "node_config.h"
#include "mesh_handler.h"

static const char *TAG = "MESH";

/* Saved config pointer — set by mesh_handler_start */
static const node_config_t *s_cfg = NULL;

/* TX / RX buffers */
static uint8_t s_tx_buf[256];
static uint8_t s_rx_buf[1500];

/* ======================== MESH EVENT HANDLER ======================== */
static void mesh_event_handler(void *arg, esp_event_base_t event_base,
                               int32_t event_id, void *event_data)
{
    switch ((mesh_event_id_t)event_id)
    {
    case MESH_EVENT_STARTED:
        ESP_LOGI(TAG, "Mesh started");
        break;

    case MESH_EVENT_STOPPED:
        ESP_LOGI(TAG, "Mesh stopped");
        break;

    case MESH_EVENT_PARENT_CONNECTED:
    {
        mesh_event_connected_t *ev = (mesh_event_connected_t *)event_data;
        char mac_str[18];
        const uint8_t *b = ev->connected.bssid;
        snprintf(mac_str, sizeof(mac_str), "%02x:%02x:%02x:%02x:%02x:%02x",
                 (unsigned)b[0], (unsigned)b[1], (unsigned)b[2],
                 (unsigned)b[3], (unsigned)b[4], (unsigned)b[5]);
        ESP_LOGI(TAG, "Parent connected  MAC: %s  layer: %d", mac_str, ev->self_layer);
        xEventGroupSetBits(s_event_group, PARENT_CONNECTED_BIT);
        break;
    }

    case MESH_EVENT_PARENT_DISCONNECTED:
    {
        mesh_event_disconnected_t *ev = (mesh_event_disconnected_t *)event_data;
        ESP_LOGW(TAG, "Parent disconnected  reason: %d", ev->reason);
        xEventGroupClearBits(s_event_group, PARENT_CONNECTED_BIT);
        break;
    }

    case MESH_EVENT_ROOT_ADDRESS:
    {
        mesh_event_root_address_t *ev = (mesh_event_root_address_t *)event_data;
        char root_mac[18];
        const uint8_t *r = ev->addr;
        snprintf(root_mac, sizeof(root_mac), "%02x:%02x:%02x:%02x:%02x:%02x",
                 (unsigned)r[0], (unsigned)r[1], (unsigned)r[2],
                 (unsigned)r[3], (unsigned)r[4], (unsigned)r[5]);
        ESP_LOGI(TAG, "Root address: %s", root_mac);
        break;
    }

    case MESH_EVENT_CHANNEL_SWITCH:
    {
        mesh_event_channel_switch_t *ev = (mesh_event_channel_switch_t *)event_data;
        ESP_LOGI(TAG, "Channel switch -> %d", ev->channel);
        break;
    }

    default:
        ESP_LOGD(TAG, "Unhandled mesh event: %" PRId32, event_id);
        break;
    }
}

/* ======================== TX TASK ========================
 * Waits for PARENT_CONNECTED_BIT, then sends a JSON payload to
 * the root (hub) every 5 s. NULL destination = send to root.
 * ======================================================= */
static void mesh_tx_task(void *arg)
{
    while (1)
    {
        /* Block until we have a parent */
        xEventGroupWaitBits(s_event_group, PARENT_CONNECTED_BIT,
                            false, true, portMAX_DELAY);

        int len = snprintf((char *)s_tx_buf, sizeof(s_tx_buf),
                           "{\"node_name\":\"%s\",\"modules\":[{\"name\":\"dummy\",\"state\":{}}]}",
                           s_cfg ? s_cfg->node_name : "node1");

        mesh_data_t data = {
            .data = s_tx_buf,
            .size = (uint16_t)len,
            .proto = MESH_PROTO_BIN,
            .tos = MESH_TOS_P2P,
        };

        esp_err_t err = esp_mesh_send(NULL, &data, MESH_DATA_P2P, NULL, 0);
        if (err == ESP_OK)
            ESP_LOGI(TAG, "TX -> root: %s", (char *)s_tx_buf);
        else
            ESP_LOGW(TAG, "mesh_send failed: %s", esp_err_to_name(err));

        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}

/* ======================== RX TASK ========================
 * Blocks on esp_mesh_recv. Logs any received command JSON.
 * ======================================================= */
static void mesh_rx_task(void *arg)
{
    mesh_addr_t from;
    mesh_data_t data;
    int flag = 0;

    while (1)
    {
        data.data = s_rx_buf;
        data.size = sizeof(s_rx_buf) - 1;

        esp_err_t err = esp_mesh_recv(&from, &data, portMAX_DELAY, &flag, NULL, 0);
        if (err == ESP_OK && data.size > 0)
        {
            s_rx_buf[data.size] = '\0';
            char from_mac[18];
            const uint8_t *f = from.addr;
            snprintf(from_mac, sizeof(from_mac), "%02x:%02x:%02x:%02x:%02x:%02x",
                     (unsigned)f[0], (unsigned)f[1], (unsigned)f[2],
                     (unsigned)f[3], (unsigned)f[4], (unsigned)f[5]);
            ESP_LOGI(TAG, "RX cmd from %s: %s", from_mac, (char *)s_rx_buf);
        }
        else if (err != ESP_ERR_MESH_TIMEOUT)
        {
            ESP_LOGW(TAG, "mesh_recv: %s", esp_err_to_name(err));
            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }
}

/* ======================== PUBLIC API ======================== */
void mesh_handler_start(const node_config_t *cfg)
{
    s_cfg = cfg;

    /* 1. Create mesh netifs (STA + AP for the mesh stack) */
    ESP_ERROR_CHECK(esp_netif_create_default_wifi_mesh_netifs(NULL, NULL));

    /* 2. WiFi init */
    wifi_init_config_t wcfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&wcfg));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_FLASH));

    /* 3. Register event handlers */
    ESP_ERROR_CHECK(esp_event_handler_register(MESH_EVENT, ESP_EVENT_ANY_ID,
                                               mesh_event_handler, NULL));

    /* 4. Build mesh_cfg_t */
    mesh_cfg_t mcfg = MESH_INIT_CONFIG_DEFAULT();

    /* Derive 6-byte mesh ID from mesh_name via FNV-1a hash */
    {
        uint32_t h = 2166136261u;
        for (const char *p = cfg->mesh_name; *p; p++)
            h = (h ^ (uint8_t)*p) * 16777619u;
        mcfg.mesh_id.addr[0] = (h >> 24) & 0xFF;
        mcfg.mesh_id.addr[1] = (h >> 16) & 0xFF;
        mcfg.mesh_id.addr[2] = (h >> 8) & 0xFF;
        mcfg.mesh_id.addr[3] = h & 0xFF;
        mcfg.mesh_id.addr[4] = ((h >> 13) ^ (h >> 5)) & 0xFF;
        mcfg.mesh_id.addr[5] = ((h >> 21) ^ (h >> 3)) & 0xFF;
    }

    /* Node does not connect to a WiFi router — only the hub (root) does */
    mcfg.router.ssid_len = 0;

    /* Mesh AP: password used between mesh peers */
    memcpy(mcfg.mesh_ap.password, cfg->mesh_pass,
           strlen(cfg->mesh_pass));
    mcfg.mesh_ap.max_connection = 6;

    /* 5. Init mesh, apply config, set topology + type, start */
    ESP_ERROR_CHECK(esp_mesh_init());
    ESP_ERROR_CHECK(esp_mesh_set_config(&mcfg));
    ESP_ERROR_CHECK(esp_mesh_set_topology(MESH_TOPO_TREE));
    ESP_ERROR_CHECK(esp_mesh_set_type(MESH_LEAF));
    ESP_ERROR_CHECK(esp_mesh_start());

    ESP_LOGI(TAG, "Mesh started as LEAF (TOPO_TREE), node_name=%s mesh_name=%s",
             cfg->node_name, cfg->mesh_name);

    /* 6. Launch TX + RX tasks */
    xTaskCreate(mesh_tx_task, "mesh_tx", 4096, NULL, 5, NULL);
    xTaskCreate(mesh_rx_task, "mesh_rx", 4096, NULL, 5, NULL);
}
