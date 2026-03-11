/**
 * ESP-MESH Root Node - Entry Point
 * - background task monitors GPIO0 (BOOT btn) at all times
 * - hold 3 s from anywhere → erase NVS config → reboot → setup mode
 * - normal boot with NVS config → run mode directly
 */
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_log.h>
#include <esp_netif.h>
#include <esp_event.h>
#include <esp_system.h>
#include <nvs_flash.h>
#include "driver/gpio.h"

#include "app_config.h"
#include "web_config.h"
#include "wifi_sta.h"
#include "mqtt_handler.h"
#include "mesh_handler.h"

static const char *TAG = "MAIN";

/* Shared globals */
app_config_t g_config = {0};
EventGroupHandle_t s_event_group = NULL;
esp_mqtt_client_handle_t s_mqtt_client = NULL;

/* ---- Button monitor task ---- */
#define SETUP_HOLD_MS 3000
#define SETUP_POLL_MS 100

static void button_monitor_task(void *arg)
{
   gpio_reset_pin(SETUP_MODE_GPIO);
   gpio_set_direction(SETUP_MODE_GPIO, GPIO_MODE_INPUT);
   gpio_set_pull_mode(SETUP_MODE_GPIO, GPIO_PULLUP_ONLY);

   while (1)
   {
      /* Wait for button press */
      if (gpio_get_level(SETUP_MODE_GPIO) != 0)
      {
         vTaskDelay(pdMS_TO_TICKS(SETUP_POLL_MS));
         continue;
      }

      /* Button down — measure hold time */
      int held_ms = 0;
      while (gpio_get_level(SETUP_MODE_GPIO) == 0)
      {
         vTaskDelay(pdMS_TO_TICKS(SETUP_POLL_MS));
         held_ms += SETUP_POLL_MS;
         if (held_ms >= SETUP_HOLD_MS)
         {
            ESP_LOGW(TAG, "GPIO0 held 3s -> erasing config, rebooting...");
            app_config_erase_nvs();
            vTaskDelay(pdMS_TO_TICKS(200));
            esp_restart();
         }
      }
      /* Released before 3 s — ignore */
   }
}

void app_main(void)
{
   esp_err_t ret = nvs_flash_init();
   if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND)
   {
      ESP_ERROR_CHECK(nvs_flash_erase());
      ret = nvs_flash_init();
   }
   ESP_ERROR_CHECK(ret);
   ESP_ERROR_CHECK(esp_netif_init());
   ESP_ERROR_CHECK(esp_event_loop_create_default());
   s_event_group = xEventGroupCreate();

   /* Start button monitor immediately so it works in any mode */
   xTaskCreate(button_monitor_task, "btn_monitor", 2048, NULL, 5, NULL);

   if (app_config_load_nvs(&g_config) != ESP_OK)
   {
      /* No saved config → must go through setup */
      ESP_LOGI(TAG, "===== SETUP MODE =====");
      web_config_start_ap();
      xEventGroupWaitBits(s_event_group, CONFIG_DONE_BIT, false, true, portMAX_DELAY);
      vTaskDelay(pdMS_TO_TICKS(1000));
      web_config_stop_ap();
      vTaskDelay(pdMS_TO_TICKS(500));
   }
   else
   {
      ESP_LOGI(TAG, "Config loaded from NVS, entering run mode");
   }

   ESP_LOGI(TAG, "===== RUN MODE =====");
   wifi_sta_connect();
   mqtt_start();
   mesh_start_recv_task();
   ESP_LOGI(TAG, "mesh<->MQTT bridge active");
}
