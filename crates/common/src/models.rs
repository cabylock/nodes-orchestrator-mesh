use serde::{Deserialize, Serialize};

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct NodeCommand {
    pub command: String,
    pub target_module: Option<String>,
    pub params: Option<serde_json::Value>,
}
