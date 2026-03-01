mod config;
mod wifi_manager;
mod web_server;
mod mesh;
mod mqtt;

use std::sync::{Arc, Mutex};
use esp_idf_svc::eventloop::EspSystemEventLoop;
use esp_idf_svc::nvs::EspDefaultNvsPartition;
use esp_idf_hal::peripherals::Peripherals;
use log::info;

fn main() -> anyhow::Result<()> {
    esp_idf_svc::sys::link_patches();
    esp_idf_svc::log::EspLogger::initialize_default();
    
    info!("Starting Hub Node...");

    let peripherals = Peripherals::take()?;
    let sys_loop = EspSystemEventLoop::take()?;
    let nvs_partition = EspDefaultNvsPartition::take()?;
    
    let mut config_mgr = config::ConfigManager::new(nvs_partition.clone())?;
    let mut wifi_mgr = wifi_manager::WifiManager::new(peripherals.modem, sys_loop, nvs_partition)?;

    let saved_config = config_mgr.load_config().unwrap_or(None);

    if let Some(cfg) = saved_config {
        info!("Found configuration in NVS. Starting in Gateway Mode (AP+STA).");
        wifi_mgr.start_ap_sta_mode(&cfg)?;
        
        mesh::start_mesh_gateway(&cfg);

        let on_command: mqtt::CommandCallback = Arc::new(Mutex::new(Some(Box::new(
            |node_id: &str, payload: &str| {
                info!("Command for node {}: {}", node_id, payload);
                // TODO: forward command to mesh node
            },
        ))));

        let mut mqtt_client = mqtt::HubMqttClient::new(&cfg, on_command)?;
        mqtt_client.announce_online()?;
        mqtt_client.subscribe_commands()?;

        loop {
            std::thread::sleep(std::time::Duration::from_secs(1));
        }

    } else {
        info!("No configuration found in NVS. Starting in Setup Mode (AP only).");
        wifi_mgr.start_ap_mode("ESP-MESH-SETUP")?;
        
        let shared_config = Arc::new(Mutex::new(None));
        let _server = web_server::start_server(shared_config.clone())?;
        
        loop {
            std::thread::sleep(std::time::Duration::from_millis(500));
            let mut got_config = None;
            if let Ok(mut lock) = shared_config.lock() {
                if lock.is_some() {
                    got_config = lock.take();
                }
            }
            
            if let Some(cfg) = got_config {
                info!("Saving new configuration to NVS and rebooting...");
                config_mgr.save_config(&cfg).map_err(|e| anyhow::anyhow!(e))?;
                unsafe { esp_idf_sys::esp_restart(); }
            }
        }
    }
}
