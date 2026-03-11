use esp_idf_sys::EspError;
use esp_idf_svc::nvs::{EspDefaultNvsPartition, EspNvs, NvsDefault};
use serde::{Deserialize, Serialize};

const CONFIG_NAMESPACE: &str = "hub_config";
const CONFIG_KEY: &str = "creds";

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct HubConfig {
    pub wi_fi_ssid: String,
    pub wi_fi_pass: String,
    pub mesh_router_ssid: String,
    pub mesh_router_pass: String,
    // Store as hex string, e.g., "777777777777"
    pub mesh_id: String,
    // e.g., "mqtt://192.168.1.100:1883"
    pub mqtt_broker_url: String,
}

pub struct ConfigManager {
    nvs: EspNvs<NvsDefault>,
}

impl ConfigManager {
    pub fn new(partition: EspDefaultNvsPartition) -> Result<Self, EspError> {
        let nvs = EspNvs::new(partition, CONFIG_NAMESPACE, true)?;
        Ok(Self { nvs })
    }

    pub fn load_config(&mut self) -> Result<Option<HubConfig>, String> {
        let len = self.nvs.blob_len(CONFIG_KEY).map_err(|e| e.to_string())?;
        
        if let Some(len) = len {
            let mut blob = vec![0u8; len];
            self.nvs.get_blob(CONFIG_KEY, &mut blob).map_err(|e| e.to_string())?;
            let config: HubConfig = serde_json::from_slice(&blob).map_err(|e| e.to_string())?;
            return Ok(Some(config));
        }
        
        Ok(None)
    }

    pub fn save_config(&mut self, config: &HubConfig) -> Result<(), String> {
        let json_bytes = serde_json::to_vec(config).map_err(|e| e.to_string())?;
        self.nvs.set_blob(CONFIG_KEY, &json_bytes).map_err(|e| e.to_string())?;
        Ok(())
    }

    /// Clear config from NVS (factory reset). Reboot required.
    pub fn clear_config(&mut self) -> Result<(), String> {
        let _ = self.nvs.remove(CONFIG_KEY).map_err(|e| e.to_string())?;
        Ok(())
    }
}