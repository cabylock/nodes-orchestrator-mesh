mod influx_writer;
mod models;
mod mqtt_handler;
mod routes;

use axum::Router;
use axum::routing::{get, post};
use routes::AppState;
use std::net::SocketAddr;
use tower_http::services::ServeDir;
use tracing::info;

use influx_writer::InfluxWriter;

#[tokio::main]
async fn main() -> anyhow::Result<()> {

    dotenvy::dotenv().ok();
    tracing_subscriber::fmt::init();

    let mqtt_host = std::env::var("MQTT_HOST").unwrap_or_else(|_| "localhost".into());
    let mqtt_port: u16 = std::env::var("MQTT_PORT")
        .unwrap_or_else(|_| "1883".into())
        .parse()
        .unwrap_or(1883);
    let dashboard_port: u16 = std::env::var("DASHBOARD_PORT")
        .unwrap_or_else(|_| "3000".into())
        .parse()
        .unwrap_or(3000);

    let influx = InfluxWriter::from_env();
    if influx.is_none() {
        tracing::warn!(
            "InfluxDB not configured — set INFLUXDB_URL / INFLUXDB_TOKEN / INFLUXDB_DATABASE in .env to enable persistence"
        );
    }

    info!("Connecting to MQTT broker at {}:{}", mqtt_host, mqtt_port);
    let mqtt = mqtt_handler::MqttHandler::new(&mqtt_host, mqtt_port, influx.clone()).await?;

    let state = AppState { mqtt, influx };

    let app = Router::new()
        .route("/api/meshes", get(routes::get_meshes))
        .route("/api/cmd/{mesh_id}/{node_id}", post(routes::send_command))
        .route(
            "/api/measurements",
            get(routes::list_measurements),
        )
        .route(
            "/api/history/{mesh_id}/{node_id}/{measurement}",
            get(routes::query_history),
        )
        .fallback_service(ServeDir::new(
            std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("static"),
        ))
        .with_state(state);

    let addr = SocketAddr::from(([127, 0, 0, 1], dashboard_port));
    info!("Dashboard server listening on http://localhost:{}", dashboard_port);

    let listener = tokio::net::TcpListener::bind(addr).await?;
    axum::serve(listener, app).await?;

    Ok(())
}
