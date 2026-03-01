use serde::{Deserialize, Serialize};

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct NodeData {
    pub mesh_id: String,
    pub node_id: String,
    pub modules: Vec<ModuleData>,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct ModuleData {
    pub name: String,
    pub module_type: String,
    pub state: serde_json::Value,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct NodeStatus {
    pub mesh_id: String,
    pub node_id: String,
    pub online: bool,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct NodeCommand {
    pub command: String,
    pub target_module: Option<String>,
    pub params: Option<serde_json::Value>,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(tag = "type")]
pub enum WsMessage {
    NodeData(NodeData),
    NodeStatus(NodeStatus),
    HubStatus { mesh_id: String, online: bool },
}
