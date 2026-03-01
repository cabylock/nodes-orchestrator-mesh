use crate::{enums::GpioMode, module::ModuleType, resource::ResourceType};

#[derive(Debug, Clone, serde::Serialize, serde::Deserialize)]
pub struct GpioConfig {
    pub name: String,
    pub mode: GpioMode,
}

#[derive(Debug, Clone, serde::Serialize, serde::Deserialize)]
pub enum ModuleConfig {
    Gpio(GpioConfig),
}

/// Describes a resource request (e.g. from NVS)
#[derive(Debug, Clone, serde::Serialize, serde::Deserialize)]
pub struct ResourceRequest {
    pub resource_type: ResourceType, // "gpio", "i2c", ...
    pub values: Vec<i32>,            // pin numbers, addresses, etc.
}

/// A full module entry as stored in NVS
#[derive(Debug, Clone, serde::Serialize, serde::Deserialize)]
pub struct ModuleEntry {
    pub resources: Vec<ResourceRequest>,
    pub module_type: ModuleType,
    pub config: ModuleConfig,
}
