mod button;
mod config;
mod led;
mod mesh;
mod mqtt;
mod web_server;
mod wifi_manager;

use std::sync::{Arc, Mutex};
use std::time::Duration;

use esp_idf_hal::peripherals::Peripherals;
use esp_idf_svc::eventloop::EspSystemEventLoop;
use esp_idf_svc::nvs::EspDefaultNvsPartition;
use log::info;

fn main() -> anyhow::Result<()> {
    esp_idf_svc::sys::link_patches();
    esp_idf_svc::log::EspLogger::initialize_default();

    info!("Starting Hub Node...");

    let peripherals = Peripherals::take()?;
    let sys_loop = EspSystemEventLoop::take()?;
    let nvs_partition = EspDefaultNvsPartition::take()?;

    let mut config_mgr = config::ConfigManager::new(nvs_partition.clone())?;
    let mut wifi_mgr =
        wifi_manager::WifiManager::new(peripherals.modem, sys_loop, nvs_partition)?;

    let saved_config = config_mgr.load_config().unwrap_or(None);

    if let Some(cfg) = saved_config {
        info!("Found configuration in NVS. Starting in Gateway Mode (AP+STA).");
        wifi_mgr.start_ap_sta_mode(&cfg)?;

        mesh::start_mesh_gateway(&cfg);

        let on_command: mqtt::CommandCallback = Arc::new(Mutex::new(Some(Box::new(
            |node_id: &str, payload: &str| {
                info!("Command for node {}: {}", node_id, payload);
                if mesh::send_to_node(node_id, payload) {
                    info!("Forwarded command to mesh node {}", node_id);
                } else {
                    info!("Failed to forward command to mesh node {}", node_id);
                }
            },
        ))));

        let mut mqtt_client = mqtt::HubMqttClient::new(&cfg, on_command)?;
        mqtt_client.announce_online()?;
        mqtt_client.subscribe_commands()?;

        let mut button = button::ButtonHandler::new()?;
        let mut status_led = led::StatusLed::new()?;
        info!("BOOT button: short=Web 30s, long (~3s)=Reset NVS");
        info!("LED GPIO2: chậm=Gateway, nhanh=Setup, sáng=Web");

        loop {
            status_led.tick(led::LedMode::Gateway);

            match button.poll() {
                Some(button::ButtonAction::LongPress) => {
                    info!("Long press: Clearing NVS config...");
                    if let Err(e) = config_mgr.clear_config() {
                        info!("Clear config failed: {}", e);
                    } else {
                        info!("Config cleared. Rebooting...");
                        unsafe { esp_idf_sys::esp_restart() }
                    }
                }
                Some(button::ButtonAction::ShortPress) => {
                    info!("Short press: Starting status server for 30s...");
                    status_led.set_on(true);
                    if let Ok(server) = web_server::start_status_server(&cfg) {
                        std::thread::sleep(Duration::from_secs(30));
                        drop(server);
                        info!("Status server stopped.");
                    }
                    status_led.set_on(false);
                }
                None => {}
            }

            // Receive mesh data from nodes and publish to MQTT
            while let Some((node_id, payload)) = mesh::recv_node_data() {
                if let Err(e) = mqtt_client.publish_node_data(&node_id, &payload) {
                    info!("Failed to publish node data: {:?}", e);
                }
            }

            std::thread::sleep(Duration::from_millis(100));
        }
    } else {
        info!("No configuration found in NVS. Starting in Setup Mode (AP only).");
        wifi_mgr.start_ap_mode("ESP-MESH-SETUP")?;

        let mut status_led = led::StatusLed::new()?;
        let shared_config = Arc::new(Mutex::new(None));
        let _server = web_server::start_setup_server(shared_config.clone())?;

        loop {
            status_led.tick(led::LedMode::Setup);
            std::thread::sleep(Duration::from_millis(100));
            let mut got_config = None;
            if let Ok(mut lock) = shared_config.lock() {
                if lock.is_some() {
                    got_config = lock.take();
                }
            }

            if let Some(cfg) = got_config {
                info!("Saving new configuration to NVS and rebooting...");
                config_mgr.save_config(&cfg).map_err(|e| anyhow::anyhow!(e))?;
                unsafe { esp_idf_sys::esp_restart() }
            }
        }
    }
}
