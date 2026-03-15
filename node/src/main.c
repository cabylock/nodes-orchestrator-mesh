/**
 * ESP-MESH Leaf Node — Entry Point
 *
 * Boot flow:
 *   - No saved config  → web AP "ESP-NODE-SETUP" + provisioning form
 *   - Config present   → start ESP-WIFI-MESH as LEAF
 */
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_system.h"
#include "nvs_flash.h"
#include "driver/gpio.h"

#include "node_config.h"
#include "web_provision.h"
#include "mesh_handler.h"

static const char *TAG = "MAIN";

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
                ESP_LOGW(TAG, "GPIO9 held 3s -> erasing config, rebooting...");
                node_config_erase_nvs();
                vTaskDelay(pdMS_TO_TICKS(200));
                esp_restart();
            }
        }
        /* Released before 3 s — ignore */
    }
}

/* Shared globals (declared extern in node_config.h) */
node_config_t g_config = {0};
EventGroupHandle_t s_event_group = NULL;

/* ======================== APP MAIN ======================== */
void app_main(void)
{
    /* NVS init — erase and reinit on corruption */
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

    if (!node_config_is_provisioned())
    {
        ESP_LOGI(TAG, "===== SETUP MODE =====");
        web_provision_start();
        /* Block until POST /save sets CONFIG_DONE_BIT */
        xEventGroupWaitBits(s_event_group, CONFIG_DONE_BIT,
                            false, true, portMAX_DELAY);
        web_provision_stop();
        vTaskDelay(pdMS_TO_TICKS(500));
        esp_restart(); /* Clean reboot into run mode */
    }

    ESP_LOGI(TAG, "===== RUN MODE =====");
    node_config_load_nvs(&g_config);
    ESP_LOGI(TAG, "Config: node_name=%s mesh_name=%s",
             g_config.node_name, g_config.mesh_name);
    /* mesh_tx_task and mesh_rx_task keep running; app_main is done */
    vTaskDelete(NULL);
}