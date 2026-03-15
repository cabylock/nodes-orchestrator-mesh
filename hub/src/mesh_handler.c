#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_mesh.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "lwip/ip4_addr.h"
#include "mqtt_client.h"
#include "esp_http_server.h"
#include "app_config.h"
#include "mesh_handler.h"

static const char *TAG = "MESH";

static uint8_t s_rx_buf[1500];

/* IP event handler — signals WIFI_CONNECTED_BIT when ROOT obtains an IP */
static void ip_event_handler(void *arg, esp_event_base_t base,
                             int32_t event_id, void *event_data)
{
   if (event_id == IP_EVENT_STA_GOT_IP)
   {
      ip_event_got_ip_t *ev = (ip_event_got_ip_t *)event_data;
      ESP_LOGI(TAG, "Root got IP: " IPSTR, IP2STR(&ev->ip_info.ip));
      xEventGroupSetBits(s_event_group, WIFI_CONNECTED_BIT);
   }
   else
   {
      ESP_LOGW(TAG, "Root lost IP");
      xEventGroupClearBits(s_event_group, WIFI_CONNECTED_BIT);
   }
}

/* ======================== MESH EVENT HANDLER ======================== */
static void mesh_event_handler(void *arg, esp_event_base_t base,
                               int32_t event_id, void *event_data)
{
   switch ((mesh_event_id_t)event_id)
   {
   case MESH_EVENT_STARTED:
      ESP_LOGI(TAG, "Mesh started (ROOT)");
      break;
   case MESH_EVENT_STOPPED:
      ESP_LOGI(TAG, "Mesh stopped");
      break;
   case MESH_EVENT_CHILD_CONNECTED:
   {
      mesh_event_child_connected_t *ev = (mesh_event_child_connected_t *)event_data;
      ESP_LOGI(TAG, "Child connected  aid:%d", ev->aid);
      break;
   }
   case MESH_EVENT_CHILD_DISCONNECTED:
   {
      mesh_event_child_disconnected_t *ev = (mesh_event_child_disconnected_t *)event_data;
      ESP_LOGI(TAG, "Child disconnected  aid:%d", ev->aid);
      break;
   }
   default:
      ESP_LOGD(TAG, "Unhandled mesh event: %" PRId32, event_id);
      break;
   }
}

/* ======================== PING SERVER ========================
 * After mesh starts:
 *  1. Overrides the mesh AP SSID to "mesh-<mesh_name>" so setup-mode
 *     nodes can discover the hub with a simple WiFi scan.
 *  2. Serves GET /ping returning mesh_name + mesh_id as JSON so nodes
 *     can confirm they are talking to the right hub.
 * ============================================================= */
static esp_err_t handle_ping(httpd_req_t *req)
{
   uint32_t h = 2166136261u;
   for (const char *p = g_config.mesh_name; *p; p++)
      h = (h ^ (uint8_t)*p) * 16777619u;
   uint8_t id[6];
   id[0] = (h >> 24) & 0xFF;
   id[1] = (h >> 16) & 0xFF;
   id[2] = (h >> 8) & 0xFF;
   id[3] = h & 0xFF;
   id[4] = ((h >> 13) ^ (h >> 5)) & 0xFF;
   id[5] = ((h >> 21) ^ (h >> 3)) & 0xFF;
   char resp[200];
   snprintf(resp, sizeof(resp),
            "{\"mesh_name\":\"%s\",\"mesh_id\":\"%02x:%02x:%02x:%02x:%02x:%02x\"}",
            g_config.mesh_name, id[0], id[1], id[2], id[3], id[4], id[5]);
   httpd_resp_set_type(req, "application/json");
   httpd_resp_sendstr(req, resp);
   return ESP_OK;
}

static void ping_server_task(void *arg)
{
   /* Wait for mesh AP to fully initialise before changing its SSID */
   vTaskDelay(pdMS_TO_TICKS(2000));

   /* Set mesh AP SSID to "mesh-<mesh_name>" so nodes can scan for it */
   wifi_config_t ap_cfg = {0};
   if (esp_wifi_get_config(WIFI_IF_AP, &ap_cfg) == ESP_OK)
   {
      int n = snprintf((char *)ap_cfg.ap.ssid, 32, "mesh-%.26s", g_config.mesh_name);
      ap_cfg.ap.ssid_len = (uint8_t)n;
      if (esp_wifi_set_config(WIFI_IF_AP, &ap_cfg) == ESP_OK)
         ESP_LOGI(TAG, "Mesh AP SSID: %s", (char *)ap_cfg.ap.ssid);
   }

   /* Start lightweight HTTP server serving /ping */
   httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
   cfg.server_port = 80;
   httpd_handle_t server = NULL;
   if (httpd_start(&server, &cfg) != ESP_OK)
   {
      ESP_LOGE(TAG, "Ping server start failed");
      vTaskDelete(NULL);
      return;
   }
   static const httpd_uri_t ping_uri = {
       .uri = "/ping",
       .method = HTTP_GET,
       .handler = handle_ping,
   };
   httpd_register_uri_handler(server, &ping_uri);
   ESP_LOGI(TAG, "Ping server ready — nodes can test with GET :80/ping");
   /* httpd manages its own tasks; nothing more to do here */
   vTaskDelete(NULL);
}

/* ======================== RX TASK ========================
 * Receives JSON payloads from child nodes and publishes to MQTT.
 * ========================================================= */
static void mesh_recv_task(void *arg)
{
   char data_topic[80];
   snprintf(data_topic, sizeof(data_topic), "%s/data", g_config.mqtt_topic);

   mesh_addr_t from;
   mesh_data_t data;
   int flag;

   while (1)
   {
      data.data = s_rx_buf;
      data.size = sizeof(s_rx_buf) - 1;
      flag = 0;

      esp_err_t err = esp_mesh_recv(&from, &data, portMAX_DELAY, &flag, NULL, 0);
      if (err != ESP_OK || data.size == 0)
         continue;

      s_rx_buf[data.size] = '\0';
      ESP_LOGI(TAG, "Mesh RX: %s", (char *)s_rx_buf);

      if (s_mqtt_client)
      {
         esp_mqtt_client_publish(s_mqtt_client, data_topic,
                                 (char *)s_rx_buf, (int)data.size, 1, 0);
      }
   }
}

/* ======================== PUBLIC API ======================== */
void mesh_start_recv_task(void)
{
   /* 1. Create mesh netifs (STA + AP for the mesh stack) */
   ESP_ERROR_CHECK(esp_netif_create_default_wifi_mesh_netifs(NULL, NULL));

   /* 2. WiFi init - owned here, do NOT call wifi_sta_connect() */
   wifi_init_config_t wcfg = WIFI_INIT_CONFIG_DEFAULT();
   ESP_ERROR_CHECK(esp_wifi_init(&wcfg));
   ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_FLASH));

   /* 3. Register mesh event handler + IP event handler for ROOT got/lost IP */
   ESP_ERROR_CHECK(esp_event_handler_register(MESH_EVENT, ESP_EVENT_ANY_ID,
                                              mesh_event_handler, NULL));
   ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP,
                                              ip_event_handler, NULL));
   ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_LOST_IP,
                                              ip_event_handler, NULL));

   /* 4. Build mesh_cfg_t */
   mesh_cfg_t mcfg = MESH_INIT_CONFIG_DEFAULT();

   /* Derive 6-byte mesh ID from mesh_name via FNV-1a - must match nodes */
   {
      uint32_t h = 2166136261u;
      for (const char *p = g_config.mesh_name; *p; p++)
         h = (h ^ (uint8_t)*p) * 16777619u;
      mcfg.mesh_id.addr[0] = (h >> 24) & 0xFF;
      mcfg.mesh_id.addr[1] = (h >> 16) & 0xFF;
      mcfg.mesh_id.addr[2] = (h >> 8) & 0xFF;
      mcfg.mesh_id.addr[3] = h & 0xFF;
      mcfg.mesh_id.addr[4] = ((h >> 13) ^ (h >> 5)) & 0xFF;
      mcfg.mesh_id.addr[5] = ((h >> 21) ^ (h >> 3)) & 0xFF;
   }

   /* Router: home WiFi router that ROOT (hub) connects to upstream */
   mcfg.router.ssid_len = (uint8_t)strlen(g_config.wifi_ssid);
   memcpy(mcfg.router.ssid, g_config.wifi_ssid, mcfg.router.ssid_len);
   memcpy(mcfg.router.password, g_config.wifi_pass, strlen(g_config.wifi_pass));

   /* Mesh AP password - shared with all nodes */
   memcpy(mcfg.mesh_ap.password, g_config.mesh_pass, strlen(g_config.mesh_pass));
   mcfg.mesh_ap.max_connection = 10;

   /* 5. Init mesh, apply config, set ROOT type, start */
   ESP_ERROR_CHECK(esp_mesh_init());
   ESP_ERROR_CHECK(esp_mesh_set_config(&mcfg));
   ESP_ERROR_CHECK(esp_mesh_set_topology(MESH_TOPO_TREE));
   ESP_ERROR_CHECK(esp_mesh_set_type(MESH_ROOT));
   ESP_ERROR_CHECK(esp_mesh_start());

   ESP_LOGI(TAG, "Mesh started as ROOT, mesh_name=%s wifi_ssid=%s",
            g_config.mesh_name, g_config.wifi_ssid);

   /* 6. Launch RX task + ping server */
   xTaskCreate(mesh_recv_task, "mesh_recv", 4096, NULL, 5, NULL);
   xTaskCreate(ping_server_task, "ping_srv", 4096, NULL, 4, NULL);
}
