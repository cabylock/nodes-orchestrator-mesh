#include <string.h>
#include "nvs.h"
#include "esp_log.h"
#include "app_config.h"

static const char *TAG = "APP_CFG";

#define NVS_NAMESPACE "mesh_cfg"

esp_err_t app_config_save_nvs(const app_config_t *cfg)
{
   nvs_handle_t h;
   esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h);
   if (err != ESP_OK)
   {
      ESP_LOGE(TAG, "nvs_open failed: %s", esp_err_to_name(err));
      return err;
   }
   nvs_set_str(h, "ssid", cfg->wifi_ssid);
   nvs_set_str(h, "pass", cfg->wifi_pass);
   nvs_set_str(h, "mesh_name", cfg->mesh_name);
   nvs_set_str(h, "mesh_pass", cfg->mesh_pass);
   nvs_set_str(h, "broker", cfg->mqtt_broker);
   nvs_set_str(h, "topic", cfg->mqtt_topic);
   nvs_set_str(h, "muser", cfg->mqtt_user);
   nvs_set_str(h, "mpass", cfg->mqtt_pass);
   err = nvs_commit(h);
   nvs_close(h);
   if (err == ESP_OK)
   {
      ESP_LOGI(TAG, "Config saved to NVS");
   }
   return err;
}

esp_err_t app_config_load_nvs(app_config_t *cfg)
{
   nvs_handle_t h;
   esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &h);
   if (err != ESP_OK)
   {
      /* Namespace not found = no config saved yet */
      return err;
   }
   size_t sz;
   sz = sizeof(cfg->wifi_ssid);
   err = nvs_get_str(h, "ssid", cfg->wifi_ssid, &sz);
   if (err)
      goto done;
   sz = sizeof(cfg->wifi_pass);
   err = nvs_get_str(h, "pass", cfg->wifi_pass, &sz);
   if (err)
      goto done;
   sz = sizeof(cfg->mesh_name);
   err = nvs_get_str(h, "mesh_name", cfg->mesh_name, &sz);
   if (err == ESP_ERR_NVS_NOT_FOUND)
   {
      strncpy(cfg->mesh_name, "my-mesh", sizeof(cfg->mesh_name));
      err = ESP_OK;
   }
   else if (err)
   {
      goto done;
   }
   sz = sizeof(cfg->mesh_pass);
   err = nvs_get_str(h, "mesh_pass", cfg->mesh_pass, &sz);
   if (err == ESP_ERR_NVS_NOT_FOUND)
      cfg->mesh_pass[0] = 0;
   else if (err)
      goto done;
   sz = sizeof(cfg->mqtt_broker);
   err = nvs_get_str(h, "broker", cfg->mqtt_broker, &sz);
   if (err)
      goto done;
   sz = sizeof(cfg->mqtt_topic);
   err = nvs_get_str(h, "topic", cfg->mqtt_topic, &sz);
   if (err)
      goto done;
   sz = sizeof(cfg->mqtt_user);
   err = nvs_get_str(h, "muser", cfg->mqtt_user, &sz);
   if (err == ESP_ERR_NVS_NOT_FOUND)
   {
      cfg->mqtt_user[0] = 0;
   }
   else if (err)
   {
      goto done;
   }
   sz = sizeof(cfg->mqtt_pass);
   err = nvs_get_str(h, "mpass", cfg->mqtt_pass, &sz);
   if (err == ESP_ERR_NVS_NOT_FOUND)
   {
      cfg->mqtt_pass[0] = 0;
   }
   else if (err)
   {
      goto done;
   }
   cfg->configured = true;
done:
   nvs_close(h);
   if (err == ESP_OK)
   {
      ESP_LOGI(TAG, "Config loaded from NVS: SSID=%s BROKER=%s", cfg->wifi_ssid, cfg->mqtt_broker);
   }
   return err;
}

esp_err_t app_config_erase_nvs(void)
{
   nvs_handle_t h;
   esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h);
   if (err != ESP_OK)
      return err;
   err = nvs_erase_all(h);
   if (err == ESP_OK)
      nvs_commit(h);
   nvs_close(h);
   ESP_LOGW(TAG, "NVS config erased");
   return err;
}
