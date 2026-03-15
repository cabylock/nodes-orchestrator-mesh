#include <string.h>
#include "nvs.h"
#include "esp_log.h"
#include "node_config.h"

static const char *TAG = "NODE_CFG";

esp_err_t node_config_save_nvs(const node_config_t *cfg)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NODE_NVS_NAMESPACE, NVS_READWRITE, &h);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "nvs_open failed: %s", esp_err_to_name(err));
        return err;
    }
    nvs_set_str(h, "node_name", cfg->node_name);
    nvs_set_str(h, "mesh_name", cfg->mesh_name);
    nvs_set_str(h, "mesh_pass", cfg->mesh_pass);
    err = nvs_commit(h);
    nvs_close(h);
    if (err == ESP_OK)
        ESP_LOGI(TAG, "Config saved: node_name=%s mesh_name=%s",
                 cfg->node_name, cfg->mesh_name);
    return err;
}

esp_err_t node_config_load_nvs(node_config_t *cfg)
{
    /* Populate defaults first so partial loads still work */
    strncpy(cfg->node_name, "node1", sizeof(cfg->node_name));
    cfg->mesh_name[0] = '\0';
    cfg->mesh_pass[0] = '\0';

    nvs_handle_t h;
    esp_err_t err = nvs_open(NODE_NVS_NAMESPACE, NVS_READONLY, &h);
    if (err != ESP_OK)
        return err; /* namespace not found = no config saved yet */

    size_t sz;

    sz = sizeof(cfg->node_name);
    err = nvs_get_str(h, "node_name", cfg->node_name, &sz);
    if (err && err != ESP_ERR_NVS_NOT_FOUND)
        goto done;

    sz = sizeof(cfg->mesh_name);
    err = nvs_get_str(h, "mesh_name", cfg->mesh_name, &sz);
    if (err && err != ESP_ERR_NVS_NOT_FOUND)
        goto done;

    sz = sizeof(cfg->mesh_pass);
    err = nvs_get_str(h, "mesh_pass", cfg->mesh_pass, &sz);
    if (err && err != ESP_ERR_NVS_NOT_FOUND)
        goto done;

    err = ESP_OK;
    ESP_LOGI(TAG, "Config loaded: node_name=%s mesh_name=%s",
             cfg->node_name, cfg->mesh_name);

done:
    nvs_close(h);
    return err;
}

esp_err_t node_config_erase_nvs(void)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NODE_NVS_NAMESPACE, NVS_READWRITE, &h);
    if (err != ESP_OK)
        return err;
    err = nvs_erase_all(h);
    if (err == ESP_OK)
        nvs_commit(h);
    nvs_close(h);
    ESP_LOGW(TAG, "NVS config erased");
    return err;
}

bool node_config_is_provisioned(void)
{
    node_config_t tmp;
    if (node_config_load_nvs(&tmp) != ESP_OK)
        return false;
    return tmp.mesh_name[0] != '\0';
}
