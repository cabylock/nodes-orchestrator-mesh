use common::config::ModuleEntry;
use esp_idf_svc::nvs::{EspDefaultNvsPartition, EspNvs, NvsDefault};
use esp_idf_sys::EspError;

const CONFIG_NAMESPACE: &str = "config";
const ENTRIES_KEY: &str = "entries";

pub struct NvsFactory {
    nvs: EspNvs<NvsDefault>,
}

impl NvsFactory {
    pub fn new(partition: EspDefaultNvsPartition) -> Result<Self, EspError> {
        let nvs = EspNvs::new(partition, CONFIG_NAMESPACE, true)?;
        Ok(Self { nvs })
    }

    pub fn load_entries(&mut self) -> Result<Option<Vec<ModuleEntry>>, String> {
        // Attempt to load the JSON blob
        // First get the size
        let len = self.nvs.blob_len(ENTRIES_KEY).map_err(|e| e.to_string())?;

        if let Some(len) = len {
            let mut blob = vec![0u8; len];
            self.nvs
                .get_blob(ENTRIES_KEY, &mut blob)
                .map_err(|e| e.to_string())?;
            let entries: Vec<ModuleEntry> =
                serde_json::from_slice(&blob).map_err(|e| e.to_string())?;
            return Ok(Some(entries));
        }

        Ok(None)
    }

    pub fn store_entries(&mut self, entries: &[ModuleEntry]) -> Result<(), String> {
        let json_bytes = serde_json::to_vec(entries).map_err(|e| e.to_string())?;
        self.nvs
            .set_blob(ENTRIES_KEY, &json_bytes)
            .map_err(|e| e.to_string())?;
        Ok(())
    }
}
