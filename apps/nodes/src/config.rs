use common::config::ModuleEntry;
use esp_idf_sys::EspError;
use esp_idf_svc::nvs::{EspDefaultNvsPartition, EspNvs, NvsDefault};
use serde::{Deserialize, Serialize};

const CONFIG_NAMESPACE: &str = "node_config";
const NODE_CONFIG_KEY: &str = "node";
const MODULE_ENTRIES_KEY: &str = "entries";

/// Node identity and mesh credentials for joining hub's mesh.
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct NodeConfig {
    pub mesh_id: String,
    pub node_id: String,
    pub mesh_router_ssid: String,
    pub mesh_router_pass: String,
}

impl Default for NodeConfig {
    fn default() -> Self {
        Self {
            mesh_id: "777777777777".to_string(),
            node_id: "node1".to_string(),
            mesh_router_ssid: String::new(),
            mesh_router_pass: String::new(),
        }
    }
}

pub struct ConfigManager {
    nvs: EspNvs<NvsDefault>,
}

impl ConfigManager {
    pub fn new(partition: EspDefaultNvsPartition) -> Result<Self, EspError> {
        let nvs = EspNvs::new(partition, CONFIG_NAMESPACE, true)?;
        Ok(Self { nvs })
    }

    pub fn load_node_config(&mut self) -> Result<Option<NodeConfig>, String> {
        let len = self.nvs.blob_len(NODE_CONFIG_KEY).map_err(|e| e.to_string())?;
        if let Some(len) = len {
            let mut blob = vec![0u8; len];
            self.nvs
                .get_blob(NODE_CONFIG_KEY, &mut blob)
                .map_err(|e| e.to_string())?;
            let config: NodeConfig =
                serde_json::from_slice(&blob).map_err(|e| e.to_string())?;
            return Ok(Some(config));
        }
        Ok(None)
    }

    pub fn save_node_config(&mut self, config: &NodeConfig) -> Result<(), String> {
        let json_bytes = serde_json::to_vec(config).map_err(|e| e.to_string())?;
        self.nvs
            .set_blob(NODE_CONFIG_KEY, &json_bytes)
            .map_err(|e| e.to_string())?;
        Ok(())
    }

    pub fn load_module_entries(&mut self) -> Result<Option<Vec<ModuleEntry>>, String> {
        let len = self.nvs.blob_len(MODULE_ENTRIES_KEY).map_err(|e| e.to_string())?;
        if let Some(len) = len {
            let mut blob = vec![0u8; len];
            self.nvs
                .get_blob(MODULE_ENTRIES_KEY, &mut blob)
                .map_err(|e| e.to_string())?;
            let entries: Vec<ModuleEntry> =
                serde_json::from_slice(&blob).map_err(|e| e.to_string())?;
            return Ok(Some(entries));
        }
        Ok(None)
    }

    pub fn store_module_entries(&mut self, entries: &[ModuleEntry]) -> Result<(), String> {
        let json_bytes = serde_json::to_vec(entries).map_err(|e| e.to_string())?;
        self.nvs
            .set_blob(MODULE_ENTRIES_KEY, &json_bytes)
            .map_err(|e| e.to_string())?;
        Ok(())
    }
}
