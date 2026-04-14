#include "config.h" `
#include "helper.h"
#include "rgb_led.h"
#include "mesh_controller.h"

#include <string.h>
#include <esp_mesh.h>
#include <esp_log.h>
#include <nvs_flash.h>



#define RGB_LED_GPIO 48


void init_nvs_flash(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
}

void init_tcp_ip(void)
{
    esp_netif_init();
    esp_event_loop_create_default();
}

void init_wifi(void)
{
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&cfg);

    esp_netif_create_default_wifi_ap();
    esp_netif_create_default_wifi_sta();

    esp_wifi_set_mode(WIFI_MODE_APSTA);

    esp_wifi_start();
}

void init_mesh(void)
{

    init_tcp_ip();
    init_wifi();

    mesh_cfg_t mesh_config = MESH_INIT_CONFIG_DEFAULT() ;

    mesh_config.mesh_id = str2mac(MESH_ID);
    mesh_config.router.ssid_len = strlen(MESH_ROUTER_SSID);
    mesh_config.mesh_ap.max_connection = MESH_AP_MAX_CONNECTION;

    memcpy(mesh_config.mesh_ap.password, MESH_PASSWORD, strlen(MESH_PASSWORD));
    memcpy(mesh_config.router.ssid, MESH_ROUTER_SSID, mesh_config.router.ssid_len);
    memcpy(mesh_config.router.password, MESH_ROUTER_PASSWORD, strlen(MESH_ROUTER_PASSWORD));

    esp_mesh_init();
    esp_mesh_set_config(&mesh_config);

    esp_mesh_set_type(MESH_ROOT);
    esp_mesh_set_topology(MESH_TOPO_TREE);
    esp_mesh_fix_root(true);

    // handler event for mesh
    esp_event_handler_register(MESH_EVENT,
                                           ESP_EVENT_ANY_ID,
                                           &mesh_event_handler,
                                           NULL);


    esp_mesh_start();
    
    xTaskCreate(mesh_rx_task, "mesh_rx_task", 4096, NULL, 5, NULL);

}

void app_main(void)
{
    rgb_led_init(RGB_LED_GPIO);
    
    init_nvs_flash();
    init_mesh();

    
    while (1) {
    mesh_tx_broadcast((uint8_t *)"Hello from root node!", strlen("Hello from root node!"));
    vTaskDelay(pdMS_TO_TICKS(5000));
}
}
