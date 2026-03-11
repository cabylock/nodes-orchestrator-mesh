#include <string.h>
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "app_config.h"
#include "wifi_sta.h"

static const char *TAG = "WIFI_STA";

static void wifi_event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
   if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START)
   {
      esp_wifi_connect();
   }
   else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED)
   {
      ESP_LOGW(TAG, "WiFi disconnected, retrying...");
      vTaskDelay(pdMS_TO_TICKS(2000));
      esp_wifi_connect();
   }
   else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP)
   {
      ip_event_got_ip_t *ev = (ip_event_got_ip_t *)data;
      ESP_LOGI(TAG, "Got IP: " IPSTR, IP2STR(&ev->ip_info.ip));
      xEventGroupSetBits(s_event_group, WIFI_CONNECTED_BIT);
   }
}

void wifi_sta_connect(void)
{
   esp_netif_create_default_wifi_sta();
   wifi_init_config_t wifi_cfg = WIFI_INIT_CONFIG_DEFAULT();
   ESP_ERROR_CHECK(esp_wifi_init(&wifi_cfg));

   ESP_ERROR_CHECK(esp_event_handler_instance_register(
       WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, NULL));
   ESP_ERROR_CHECK(esp_event_handler_instance_register(
       IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL, NULL));

   wifi_config_t sta_cfg = {0};
   strncpy((char *)sta_cfg.sta.ssid, g_config.wifi_ssid, sizeof(sta_cfg.sta.ssid));
   strncpy((char *)sta_cfg.sta.password, g_config.wifi_pass, sizeof(sta_cfg.sta.password));

   ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
   ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &sta_cfg));
   ESP_ERROR_CHECK(esp_wifi_start());
   ESP_LOGI(TAG, "Connecting to WiFi: %s ...", g_config.wifi_ssid);

   xEventGroupWaitBits(s_event_group, WIFI_CONNECTED_BIT, false, true, portMAX_DELAY);
   ESP_LOGI(TAG, "WiFi STA connected!");
}
