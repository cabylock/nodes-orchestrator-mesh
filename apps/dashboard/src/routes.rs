use axum::Json;
use axum::extract::{Path, Query, State};
use axum::response::IntoResponse;
use serde::Deserialize;
use std::sync::Arc;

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

// ── GET /api/measurements ────────────────────────────────────────────────────

pub async fn list_measurements(State(state): State<AppState>) -> impl IntoResponse {
    let Some(ref writer) = state.influx else {
        return Json(serde_json::json!({"error": "InfluxDB not configured"}));
    };

    match writer.list_measurements().await {
        Ok(names) => Json(serde_json::json!({"measurements": names})),
        Err(e) => Json(serde_json::json!({"error": format!("{e}")})),
    }
}

// ── GET /api/history/{mesh_id}/{node_id}/{measurement}?minutes=60 ────────────

#[derive(Deserialize)]
pub struct HistoryParams {
    /// How many minutes back to query. Defaults to 60 (= last hour).
    pub minutes: Option<u64>,
}

pub async fn query_history(
    State(state): State<AppState>,
    Path((mesh_id, node_id, measurement)): Path<(String, String, String)>,
    Query(params): Query<HistoryParams>,
) -> impl IntoResponse {
    let Some(ref writer) = state.influx else {
        return Json(serde_json::json!({"error": "InfluxDB not configured"}));
    };

    let minutes = params.minutes.unwrap_or(60);
    match writer
        .query_measurement_history(&mesh_id, &node_id, &measurement, minutes)
        .await
    {
        Ok(rows) => Json(serde_json::json!({
            "mesh_id": mesh_id,
            "node_id": node_id,
            "measurement": measurement,
            "minutes": minutes,
            "count": rows.len(),
            "rows": rows,
        })),
        Err(e) => Json(serde_json::json!({"error": format!("{e}")})),
    }
}
