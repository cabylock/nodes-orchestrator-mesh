use common::command::{GpioCommand, ModuleCommand};
use common::module::{Module, ModuleEvent};
use esp_idf_hal::peripherals::Peripherals;
use std::collections::HashMap;

mod config;
mod data_sender;
mod module_factory;
mod mesh;
mod resource_factory;

use config::{ConfigManager, NodeConfig};
use esp_idf_svc::nvs::EspDefaultNvsPartition;
use module_factory::ModuleFactory;
use resource_factory::ResourceFactory;

fn main() {
    esp_idf_sys::link_patches();
    esp_idf_svc::log::EspLogger::initialize_default();
    log::info!("Starting node...");

    let peripherals = Peripherals::take().unwrap();
    let mut resource_factory = ResourceFactory::new(peripherals.pins);

    let nvs_partition = EspDefaultNvsPartition::take().unwrap();
    let mut config_mgr = ConfigManager::new(nvs_partition).unwrap();

    let node_config = config_mgr
        .load_node_config()
        .unwrap_or(None)
        .unwrap_or_default();

    let data_sender =
        data_sender::BufferDataSender::new(node_config.mesh_id.clone(), node_config.node_id.clone());

    // Start mesh if configured (requires mesh_router_ssid from hub config)
    let mesh_enabled = !node_config.mesh_router_ssid.is_empty();
    if mesh_enabled {
        let _ = esp_idf_svc::eventloop::EspSystemEventLoop::take();
        mesh::start_mesh_leaf(&node_config);
    } else {
        log::info!("Mesh not configured (mesh_router_ssid empty). Running without mesh.");
    }

    // ── Module configs (loaded from NVS) ──────────
    let entries = match config_mgr.load_module_entries() {
        Ok(Some(loaded)) => {
            log::info!("Loaded config from NVS.");
            loaded
        }
        Ok(None) => {
            log::info!("No config found in NVS.");
            Vec::new()
        }
        Err(e) => {
            log::error!("Failed to load config from NVS: {}", e);
            Vec::new()
        }
    };

    let mut registry: HashMap<String, Box<dyn Module>> = HashMap::new();
    for entry in entries {
        let module =
            ModuleFactory::create(entry, &mut resource_factory, data_sender.clone()).unwrap();
        registry.insert(module.name().to_string(), module);
    }

    let mut tick: u32 = 0;
    loop {
        // Handle incoming commands from hub (via mesh)
        if mesh_enabled {
            while let Some(payload) = mesh::recv_command() {
                if let Ok(cmd) = serde_json::from_str::<common::models::NodeCommand>(&payload) {
                    if let Some(module_name) = cmd.target_module {
                        if let Some(module) = registry.get_mut(&module_name) {
                            let event = parse_command_to_event(&cmd);
                            let _ = module.sub_event(&event);
                        }
                    }
                }
            }
        }

        for module in registry.values_mut() {
            module.run();
        }

        // Flush data to mesh periodically
        if mesh_enabled && tick % 10 == 0 {
            if let Some(json) = data_sender.to_node_data_json() {
                mesh::send_to_root(&json);
            }
        }
        tick = tick.wrapping_add(1);

        esp_idf_hal::delay::FreeRtos::delay_ms(100);
    }
}

fn parse_command_to_event(cmd: &common::models::NodeCommand) -> ModuleEvent {
    let mc = match cmd.command.as_str() {
        "SetHigh" => ModuleCommand::Gpio(GpioCommand::SetHigh),
        "SetLow" => ModuleCommand::Gpio(GpioCommand::SetLow),
        "Toggle" => ModuleCommand::Gpio(GpioCommand::Toggle),
        "Read" => ModuleCommand::Gpio(GpioCommand::Read),
        _ => return ModuleEvent::Command(ModuleCommand::Gpio(GpioCommand::Read)),
    };
    ModuleEvent::Command(mc)
}
