use axum::Json;
use axum::extract::ws::{Message, WebSocket, WebSocketUpgrade};
use axum::extract::{Path, Query, State};
use axum::response::IntoResponse;
use serde::Deserialize;
use std::sync::Arc;
use tracing::warn;

use crate::influx_writer::InfluxWriter;
use crate::models::NodeCommand;
use crate::mqtt_handler::MqttHandler;

/// Shared application state – cheaply cloneable (all fields are Arcs).
#[derive(Clone)]
pub struct AppState {
    pub mqtt: Arc<MqttHandler>,
    pub influx: Option<Arc<InfluxWriter>>,
}

// ── GET /api/meshes ──────────────────────────────────────────────────────────

pub async fn get_meshes(State(state): State<AppState>) -> impl IntoResponse {
    let store = state.mqtt.mesh_store.read().await;
    let meshes: Vec<serde_json::Value> = store
        .iter()
        .map(|(mesh_id, s)| {
            let nodes: Vec<_> = s.nodes.values().cloned().collect();
            serde_json::json!({ "mesh_id": mesh_id, "hub_online": s.hub_online, "nodes": nodes })
        })
        .collect();
    Json(serde_json::Value::Array(meshes))
}

// ── POST /api/cmd/{mesh_id}/{node_id} ────────────────────────────────────────

pub async fn send_command(
    State(state): State<AppState>,
    Path((mesh_id, node_id)): Path<(String, String)>,
    Json(cmd): Json<NodeCommand>,
) -> impl IntoResponse {
    let payload = serde_json::to_string(&cmd).unwrap_or_default();
    match state
        .mqtt
        .publish_command(&mesh_id, &node_id, &payload)
        .await
    {
        Ok(_) => Json(serde_json::json!({"status": "ok"})),
        Err(e) => Json(serde_json::json!({"status": "error", "message": format!("{e}")})),
    }
}

// ── GET /api/history/{mesh_id}/{node_id}?range=1h ───────────────────────────

#[derive(Deserialize)]
pub struct HistoryParams {
    /// InfluxDB duration string: e.g. "30m", "1h", "7d". Defaults to "1h".
    pub range: Option<String>,
}

pub async fn query_history(
    State(state): State<AppState>,
    Path((mesh_id, node_id)): Path<(String, String)>,
    Query(params): Query<HistoryParams>,
) -> impl IntoResponse {
    let Some(ref writer) = state.influx else {
        return Json(serde_json::json!({
            "error": "InfluxDB not configured — set INFLUXDB_URL, INFLUXDB_TOKEN, INFLUXDB_ORG, INFLUXDB_BUCKET in .env"
        }));
    };

    let range = params.range.as_deref().unwrap_or("1h");
    match writer.query_node_history(&mesh_id, &node_id, range).await {
        Ok(rows) => Json(serde_json::json!({
            "mesh_id": mesh_id,
            "node_id": node_id,
            "range": range,
            "count": rows.len(),
            "rows": rows,
        })),
        Err(e) => Json(serde_json::json!({ "error": format!("{e}") })),
    }
}

// ── WebSocket /ws ─────────────────────────────────────────────────────────────

pub async fn ws_handler(ws: WebSocketUpgrade, State(state): State<AppState>) -> impl IntoResponse {
    ws.on_upgrade(move |socket| handle_ws(socket, state.mqtt))
}

async fn handle_ws(mut socket: WebSocket, handler: Arc<MqttHandler>) {
    let mut rx = handler.broadcast_tx.subscribe();

    loop {
        tokio::select! {
            msg = rx.recv() => {
                match msg {
                    Ok(ws_msg) => {
                        if let Ok(json) = serde_json::to_string(&ws_msg) {
                            if socket.send(Message::Text(json.into())).await.is_err() {
                                break;
                            }
                        }
                    }
                    Err(_) => break,
                }
            }
            incoming = socket.recv() => {
                match incoming {
                    Some(Ok(_)) => {}
                    _ => break,
                }
            }
        }
    }

    warn!("WebSocket client disconnected");
}
