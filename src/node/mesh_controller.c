#include "config.h"
#include "mesh_controller.h"
#include "rgb_led.h"

void mesh_event_handler(void *arg,
                        esp_event_base_t event_base,
                        int32_t event_id,
                        void *event_data)
{
   switch (event_id)
   {

   case MESH_EVENT_STARTED:

      rgb_led_set_color(0, 255, 0);   // Green
      vTaskDelay(pdMS_TO_TICKS(500)); // Delay
      rgb_led_clear();

      break;

   case MESH_EVENT_PARENT_CONNECTED:
   {
      mesh_event_connected_t *event = (mesh_event_connected_t *)event_data;

      rgb_led_set_color(0, 0, 255);   // Blue
      vTaskDelay(pdMS_TO_TICKS(500)); // Delay
      rgb_led_clear();

      mesh_tx_root((uint8_t *)"Hello from child node!", strlen("Hello from child node!"));

      break;
   }

   case MESH_EVENT_PARENT_DISCONNECTED:
   {
      mesh_event_disconnected_t *event = (mesh_event_disconnected_t *)event_data;

      rgb_led_set_color(255, 0, 0);   // Red
      vTaskDelay(pdMS_TO_TICKS(500)); // Delay
      rgb_led_clear();

      break;
   }

   default:
      rgb_led_set_color(255, 255, 0); // Yellow
      vTaskDelay(pdMS_TO_TICKS(500)); // Delay
      rgb_led_clear();
   }
}

void mesh_tx_root(uint8_t *data, size_t len)
{
   mesh_addr_t dest_addr = {0};

   // Send to root node
   dest_addr.mip.ip4.addr = 0; // 0 = root in ESP-MESH routing

   mesh_data_t mesh_data = {
       .data = data,
       .size = len,
       .proto = MESH_PROTO_BIN,
       .tos = MESH_TOS_P2P};

   esp_err_t err = esp_mesh_send(&dest_addr, &mesh_data, MESH_DATA_P2P, NULL, 0);
}

void mesh_rx_task(void *arg)
{
   mesh_addr_t from;
   mesh_data_t data;
   int flag;

   uint8_t rx_buf[1500];

   data.data = rx_buf;
   data.size = sizeof(rx_buf);

   while (1)
   {
      esp_err_t err = esp_mesh_recv(&from, &data, portMAX_DELAY, &flag, NULL, 0);

      if (err == ESP_OK)
      {
         ESP_LOGI(NODE_TAG, "Received data: %.*s", data.size, data.data);
         rgb_led_set_color(0, 255, 255); // Cyan
         vTaskDelay(pdMS_TO_TICKS(500)); // Delay
         rgb_led_clear();
      }
   }
}