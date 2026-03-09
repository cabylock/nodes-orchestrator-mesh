//! DataSender implementations for nodes.
//! MeshDataSender sends to hub via ESP-Mesh (when mesh is running).
//! BufferDataSender buffers data for aggregation (used when mesh not ready).

use common::data_sender::DataSender;
use std::collections::HashMap;
use std::sync::{Arc, Mutex};

/// Buffers module data and exposes it for aggregation into NodeData.
/// Used when mesh is not yet connected or for testing.
pub struct BufferDataSender {
    mesh_id: String,
    node_id: String,
    modules: Mutex<HashMap<String, (String, String)>>, // name -> (module_type, state)
}

impl BufferDataSender {
    pub fn new(mesh_id: String, node_id: String) -> Arc<Self> {
        Arc::new(Self {
            mesh_id,
            node_id,
            modules: Mutex::new(HashMap::new()),
        })
    }

    /// Build NodeData JSON from buffered module states.
    pub fn to_node_data_json(&self) -> Option<String> {
        let modules = self.modules.lock().ok()?;
        if modules.is_empty() {
            return None;
        }
        let modules_vec: Vec<serde_json::Value> = modules
            .iter()
            .map(|(name, (module_type, state))| {
                let state: serde_json::Value =
                    serde_json::from_str(state).unwrap_or(serde_json::Value::String(state.clone()));
                serde_json::json!({
                    "name": name,
                    "module_type": module_type,
                    "state": state
                })
            })
            .collect();
        let node_data = serde_json::json!({
            "mesh_id": self.mesh_id,
            "node_id": self.node_id,
            "modules": modules_vec
        });
        Some(node_data.to_string())
    }
}

impl DataSender for BufferDataSender {
    fn send(&self, module_name: &str, module_type: &str, state: &str) {
        if let Ok(mut m) = self.modules.lock() {
            m.insert(
                module_name.to_string(),
                (module_type.to_string(), state.to_string()),
            );
        }
    }
}
