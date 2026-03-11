#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "mqtt_client.h"
#include "app_config.h"
#include "mesh_handler.h"

static const char *TAG = "MESH";

/*
 * Simulates receiving data from mesh child nodes.
 * In production, replace with esp_mesh_recv() in a loop.
 */
static void mesh_recv_task(void *arg)
{
   char data_topic[80];
   snprintf(data_topic, sizeof(data_topic), "%s/data", g_config.mqtt_topic);

   int seq = 0;
   char payload[256];

   while (1)
   {
      vTaskDelay(pdMS_TO_TICKS(5000));
      seq++;

      snprintf(payload, sizeof(payload),
               "{\"node\":\"child-%02d\",\"seq\":%d,\"temp\":%.1f,\"hum\":%.1f}",
               (seq % 5) + 1, seq, 24.0 + (seq % 10) * 0.3, 55.0 + (seq % 8));

      ESP_LOGI(TAG, "[MESH RX stub] %s", payload);

      if (s_mqtt_client)
      {
         int msg_id = esp_mqtt_client_publish(s_mqtt_client, data_topic, payload, 0, 1, 0);
         ESP_LOGI(TAG, "Published to %s (msg_id=%d)", data_topic, msg_id);
      }
   }
}

void mesh_start_recv_task(void)
{
   ESP_LOGI(TAG, "ESP-MESH Root init (stub)");
   // TODO: esp_mesh_init(), esp_mesh_set_config(), esp_mesh_start()
   xTaskCreate(mesh_recv_task, "mesh_recv", 4096, NULL, 5, NULL);
}
