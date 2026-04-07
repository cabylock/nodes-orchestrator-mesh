#include <string.h>
#include <esp_mesh.h>
#include <esp_log.h>
#include <nvs_flash.h>

const char *TAG = "HUB";
const char *MESH_ID = "mesh_hub";
const char *MESH_PASSWORD = "mesh_password";
const char *MESH_ROUTER_SSID = "mesh_ssid";
const char *MESH_ROUTER_PASSWORD = "mesh_password";

mesh_addr_t str2mac(const char *input)
{
    mesh_addr_t addr = {0};
    addr.addr[0] = 0x02; /* locally administered MAC flag */

    uint32_t h = 5381;
    const char *p = input;
    while (*p)
        h = ((h << 5) + h) ^ *p++;
    addr.addr[1] = (h >> 24) & 0xFF;
    addr.addr[2] = (h >> 16) & 0xFF;
    addr.addr[3] = (h >>  8) & 0xFF;
    addr.addr[4] =  h        & 0xFF;
    addr.addr[5] = strlen(input) & 0xFF;

    return addr;
}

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
    esp_wifi_set_mode(WIFI_MODE_APSTA);
    esp_wifi_start();
}

void init_mesh(void)
{

    init_tcp_ip();
    init_wifi();

    mesh_cfg_t mesh_config = MESH_INIT_CONFIG_DEFAULT() ;

    mesh_config.mesh_id = str2mac(MESH_ID);
    memcpy(mesh_config.mesh_ap.password, MESH_PASSWORD, strlen(MESH_PASSWORD));
    mesh_config.router.ssid_len = strlen(MESH_ROUTER_SSID);
    memcpy(mesh_config.router.ssid, MESH_ROUTER_SSID, mesh_config.router.ssid_len);
    memcpy(mesh_config.router.password, MESH_ROUTER_PASSWORD, strlen(MESH_ROUTER_PASSWORD));

    esp_mesh_init();
    esp_mesh_set_config(&mesh_config);

    esp_mesh_set_type(MESH_ROOT);
    esp_mesh_set_topology(MESH_TOPO_TREE);
    esp_mesh_fix_root(true);

    esp_mesh_start();

}

void app_main(void)
{
    init_nvs_flash();
    init_mesh();

}
