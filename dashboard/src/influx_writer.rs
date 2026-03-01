use std::sync::Arc;

use futures::stream;
use influxdb2::{Client, models::DataPoint};
use tracing::{error, info};

use crate::models::NodeData;

pub struct InfluxWriter {
    client: Client,
    url: String,
    token: String,
    pub org: String,
    pub bucket: String,
}

impl InfluxWriter {
    /// Build from environment variables. Returns None if any required var is missing.
    pub fn from_env() -> Option<Arc<Self>> {
        let url = std::env::var("INFLUXDB_URL").ok()?;
        let token = std::env::var("INFLUXDB_TOKEN").ok()?;
        let org = std::env::var("INFLUXDB_ORG").ok()?;
        let bucket = std::env::var("INFLUXDB_BUCKET").ok()?;
        info!("InfluxDB writer initialised → {url}  org={org}  bucket={bucket}");
        Some(Arc::new(Self {
            client: Client::new(&url, &org, &token),
            url,
            token,
            org,
            bucket,
        }))
    }

    /// Write all module states from a node's data message as separate InfluxDB points.
    /// Measurement = module name; tags = mesh_id, node_id, module_type.
    pub async fn write_node_data(&self, data: &NodeData) {
        let mut points: Vec<DataPoint> = Vec::new();

        for module in &data.modules {
            let mut builder = DataPoint::builder(&module.name)
                .tag("mesh_id", &data.mesh_id)
                .tag("node_id", &data.node_id)
                .tag("module_type", &module.module_type);

            if let serde_json::Value::Object(map) = &module.state {
                for (k, v) in map {
                    builder = match v {
                        serde_json::Value::Number(n) => {
                            if let Some(f) = n.as_f64() {
                                builder.field(k.as_str(), f)
                            } else {
                                builder
                            }
                        }
                        serde_json::Value::Bool(b) => builder.field(k.as_str(), *b),
                        serde_json::Value::String(s) => builder.field(k.as_str(), s.as_str()),
                        _ => builder,
                    };
                }
            }

            match builder.build() {
                Ok(p) => points.push(p),
                Err(e) => error!("DataPoint build failed (module={}): {e}", module.name),
            }
        }

        if points.is_empty() {
            return;
        }

        if let Err(e) = self.client.write(&self.bucket, stream::iter(points)).await {
            error!("InfluxDB write error: {e}");
        }
    }

    /// Query historical data for a specific node using Flux.
    /// `range` is a InfluxDB duration string e.g. "1h", "30m", "7d".
    /// Returns rows as JSON objects (each row is one time-point with all fields as keys).
    pub async fn query_node_history(
        &self,
        mesh_id: &str,
        node_id: &str,
        range: &str,
    ) -> anyhow::Result<Vec<serde_json::Value>> {
        let flux = format!(
            r#"from(bucket: "{bucket}")
  |> range(start: -{range})
  |> filter(fn: (r) => r["mesh_id"] == "{mesh_id}" and r["node_id"] == "{node_id}")
  |> pivot(rowKey:["_time"], columnKey: ["_field"], valueColumn: "_value")
  |> sort(columns: ["_time"], desc: true)"#,
            bucket = self.bucket,
        );

        let http = reqwest::Client::new();
        let resp = http
            .post(format!("{}/api/v2/query?org={}", self.url, self.org))
            .header("Authorization", format!("Token {}", self.token))
            .header("Content-Type", "application/vnd.flux")
            .body(flux)
            .send()
            .await?;

        let csv = resp.text().await?;
        Ok(parse_influx_csv(&csv))
    }
}

/// Parse InfluxDB annotated CSV into a vec of JSON objects.
/// Annotation lines (#) and InfluxDB-internal columns (_start, _stop, result, table) are skipped.
fn parse_influx_csv(csv: &str) -> Vec<serde_json::Value> {
    let mut rows: Vec<serde_json::Value> = Vec::new();
    let mut headers: Vec<String> = Vec::new();

    for line in csv.lines() {
        if line.starts_with('#') {
            continue;
        }
        if line.trim().is_empty() {
            headers.clear(); // blank line separates tables
            continue;
        }

        let cols: Vec<&str> = line.split(',').collect();

        if headers.is_empty() {
            headers = cols.iter().map(|s| s.trim().to_string()).collect();
        } else if cols.len() == headers.len() {
            let mut obj = serde_json::Map::new();
            for (name, value) in headers.iter().zip(cols.iter()) {
                let name = name.trim();
                let value = value.trim();
                // skip InfluxDB internal / table-index columns
                if matches!(name, "" | "result" | "table" | "_start" | "_stop") {
                    continue;
                }
                if let Ok(n) = value.parse::<f64>() {
                    obj.insert(name.to_string(), serde_json::json!(n));
                } else {
                    obj.insert(name.to_string(), serde_json::json!(value));
                }
            }
            if !obj.is_empty() {
                rows.push(serde_json::Value::Object(obj));
            }
        }
    }

    rows
}
