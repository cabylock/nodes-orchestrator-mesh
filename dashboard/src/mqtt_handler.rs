use rumqttc::{AsyncClient, Event, MqttOptions, Packet, QoS, Transport};
use std::collections::HashMap;
use std::sync::Arc;
use tokio::sync::{RwLock, broadcast};
use tracing::{error, info};

use crate::influx_writer::InfluxWriter;
use crate::models::{NodeData, NodeStatus, WsMessage};

pub type MeshStore = Arc<RwLock<HashMap<String, MeshState>>>;

#[derive(Debug, Clone, Default)]
pub struct MeshState {
    pub hub_online: bool,
    pub nodes: HashMap<String, NodeData>,
}

pub struct MqttHandler {
    client: AsyncClient,
    pub mesh_store: MeshStore,
    pub broadcast_tx: broadcast::Sender<WsMessage>,
}

impl MqttHandler {
    pub async fn new(
        broker_host: &str,
        broker_port: u16,
        influx: Option<Arc<InfluxWriter>>,
    ) -> anyhow::Result<Arc<Self>> {
        let mut mqtt_opts = MqttOptions::new("dashboard-client", broker_host, broker_port);
        mqtt_opts.set_keep_alive(std::time::Duration::from_secs(30));

        if let (Ok(user), Ok(pass)) = (std::env::var("MQTT_USER"), std::env::var("MQTT_PASS")) {
            mqtt_opts.set_credentials(user, pass);
        }

        if broker_port == 8883 {
            mqtt_opts.set_transport(Transport::tls_with_default_config());
            info!("TLS enabled for MQTT connection");
        }

        let (client, mut eventloop) = AsyncClient::new(mqtt_opts, 64);

        let mesh_store: MeshStore = Arc::new(RwLock::new(HashMap::new()));
        let (broadcast_tx, _) = broadcast::channel::<WsMessage>(256);

        let handler = Arc::new(Self {
            client,
            mesh_store: mesh_store.clone(),
            broadcast_tx: broadcast_tx.clone(),
        });

        let store = mesh_store.clone();
        let tx = broadcast_tx.clone();
        tokio::spawn(async move {
            loop {
                match eventloop.poll().await {
                    Ok(Event::Incoming(Packet::Publish(publish))) => {
                        let topic = &publish.topic;
                        let payload = std::str::from_utf8(&publish.payload).unwrap_or("");
                        Self::handle_topic(&store, &tx, influx.as_ref(), topic, payload).await;
                    }
                    Ok(Event::Incoming(Packet::ConnAck(_))) => {
                        info!("MQTT connected to broker");
                    }
                    Err(e) => {
                        error!("MQTT eventloop error: {:?}", e);
                        tokio::time::sleep(std::time::Duration::from_secs(2)).await;
                    }
                    _ => {}
                }
            }
        });

        handler
            .client
            .subscribe("+/+/status", QoS::AtLeastOnce)
            .await?;
        handler
            .client
            .subscribe("+/+/data", QoS::AtLeastOnce)
            .await?;
        info!("MQTT subscribed to +/+/status and +/+/data");

        Ok(handler)
    }

    /// Topic format: {mesh_id}/{node_id}/{suffix}
    async fn handle_topic(
        store: &MeshStore,
        tx: &broadcast::Sender<WsMessage>,
        influx: Option<&Arc<InfluxWriter>>,
        topic: &str,
        payload: &str,
    ) {
        let parts: Vec<&str> = topic.splitn(3, '/').collect();

        match parts.as_slice() {
            [mesh_id, node_id, "status"] => {
                let online = payload == "online";
                if *node_id == "hub" {
                    store
                        .write()
                        .await
                        .entry(mesh_id.to_string())
                        .or_default()
                        .hub_online = online;
                    let _ = tx.send(WsMessage::HubStatus {
                        mesh_id: mesh_id.to_string(),
                        online,
                    });
                } else {
                    let status = NodeStatus {
                        mesh_id: mesh_id.to_string(),
                        node_id: node_id.to_string(),
                        online,
                    };
                    let _ = tx.send(WsMessage::NodeStatus(status));
                }
            }
            [mesh_id, node_id, "data"] => {
                if let Ok(mut data) = serde_json::from_str::<NodeData>(payload) {
                    data.mesh_id = mesh_id.to_string();
                    data.node_id = node_id.to_string();
                    store
                        .write()
                        .await
                        .entry(mesh_id.to_string())
                        .or_default()
                        .nodes
                        .insert(node_id.to_string(), data.clone());
                    let _ = tx.send(WsMessage::NodeData(data.clone()));

                    // Persist to InfluxDB (fire-and-forget — errors are logged, never crash the loop)
                    if let Some(writer) = influx {
                        let writer = writer.clone();
                        tokio::spawn(async move {
                            writer.write_node_data(&data).await;
                        });
                    }
                }
            }
            _ => {}
        }
    }

    pub async fn publish_command(
        &self,
        mesh_id: &str,
        node_id: &str,
        payload: &str,
    ) -> anyhow::Result<()> {
        let topic = format!("{}/{}/cmd", mesh_id, node_id);
        self.client
            .publish(&topic, QoS::AtLeastOnce, false, payload.as_bytes())
            .await?;
        info!("Published command to {}: {}", topic, payload);
        Ok(())
    }
}
