use std::sync::{Arc, Mutex};
use esp_idf_svc::mqtt::client::{EspMqttClient, EspMqttConnection, MqttClientConfiguration, QoS};
use esp_idf_svc::mqtt::client::EventPayload;
use log::{info, warn, error};
use crate::config::HubConfig;

pub struct HubMqttClient {
    client: EspMqttClient<'static>,
    mesh_id: String,
}

pub type CommandCallback = Arc<Mutex<Option<Box<dyn Fn(&str, &str) + Send + 'static>>>>;

impl HubMqttClient {
    pub fn new(config: &HubConfig, on_command: CommandCallback) -> anyhow::Result<Self> {
        let broker_url = &config.mqtt_broker_url;
        let mesh_id = config.mesh_id.clone();
        info!("Connecting to MQTT broker: {} (mesh: {})", broker_url, mesh_id);

        // LWT: {mesh_id}/hub/status -> "offline"
        let lwt_topic = format!("{}/hub/status", mesh_id);
        let lwt_topic_leaked: &'static str = Box::leak(lwt_topic.into_boxed_str());

        let lwt_cfg = esp_idf_svc::mqtt::client::LwtConfiguration {
            topic: lwt_topic_leaked,
            payload: b"offline",
            qos: QoS::AtLeastOnce,
            retain: true,
        };

        let mqtt_config = MqttClientConfiguration {
            client_id: Some("esp32-hub"),
            lwt: Some(lwt_cfg),
            ..Default::default()
        };

        let (client, mut connection) = EspMqttClient::new(broker_url, &mqtt_config)?;

        // Subscribe to {mesh_id}/+/cmd
        let cmd_prefix = format!("{}/", mesh_id);
        let prefix_clone = cmd_prefix.clone();
        let cmd_cb = on_command.clone();
        std::thread::spawn(move || {
            info!("MQTT connection thread started");
            while let Ok(event) = connection.next() {
                match event.payload() {
                    EventPayload::Connected(_) => {
                        info!("MQTT connected to broker");
                    }
                    EventPayload::Disconnected => {
                        warn!("MQTT disconnected from broker");
                    }
                    EventPayload::Received { topic, data, .. } => {
                        if let Some(topic) = topic {
                            if let Some(rest) = topic.strip_prefix(&prefix_clone) {
                                if let Some(node_id) = rest.strip_suffix("/cmd") {
                                    let payload = std::str::from_utf8(data).unwrap_or("");
                                    info!("MQTT cmd received: node={}, payload={}", node_id, payload);
                                    if let Ok(lock) = cmd_cb.lock() {
                                        if let Some(ref cb) = *lock {
                                            cb(node_id, payload);
                                        }
                                    }
                                }
                            }
                        }
                    }
                    EventPayload::Error(e) => {
                        error!("MQTT error: {}", e);
                    }
                    _ => {}
                }
            }
            warn!("MQTT connection loop ended");
        });

        Ok(Self { client, mesh_id })
    }

    pub fn announce_online(&mut self) -> anyhow::Result<()> {
        let topic = format!("{}/hub/status", self.mesh_id);
        self.client.enqueue(&topic, QoS::AtLeastOnce, true, b"online")?;
        info!("Published hub status: online (mesh: {})", self.mesh_id);
        Ok(())
    }

    pub fn subscribe_commands(&mut self) -> anyhow::Result<()> {
        let topic = format!("{}/+/cmd", self.mesh_id);
        self.client.subscribe(&topic, QoS::AtLeastOnce)?;
        info!("Subscribed to {}", topic);
        Ok(())
    }

    pub fn publish_node_data(&mut self, node_id: &str, data: &str) -> anyhow::Result<()> {
        let topic = format!("{}/{}/data", self.mesh_id, node_id);
        self.client.enqueue(&topic, QoS::AtLeastOnce, false, data.as_bytes())?;
        Ok(())
    }

    pub fn publish_node_status(&mut self, node_id: &str, status: &str) -> anyhow::Result<()> {
        let topic = format!("{}/{}/status", self.mesh_id, node_id);
        self.client.enqueue(&topic, QoS::AtLeastOnce, true, status.as_bytes())?;
        Ok(())
    }
}
