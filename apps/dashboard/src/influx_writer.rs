use std::sync::Arc;

use reqwest::Client;
use tracing::{error, info};

use crate::models::NodeData;

/// InfluxDB 3 writer / querier.
///
/// Write  → POST /api/v3/write_lp?db={database}   (line protocol body)
/// Query  → POST /api/v3/query_sql                 (JSON body, JSON response)
///
/// Authentication: `Authorization: Bearer <token>`
pub struct InfluxWriter {
    http: Client,
    url: String,
    token: String,
    pub database: String,
}

impl InfluxWriter {
    /// Build from environment variables. Returns `None` if any required var is missing.
    ///
    /// Required env vars:
    ///   INFLUXDB_URL      – e.g. http://localhost:8181
    ///   INFLUXDB_TOKEN    – database token (use empty string "" if auth is disabled)
    ///   INFLUXDB_DATABASE – database / bucket name
    pub fn from_env() -> Option<Arc<Self>> {
        let url = std::env::var("INFLUXDB_URL").ok()?;
        let token = std::env::var("INFLUXDB_TOKEN").ok()?;
        let database = std::env::var("INFLUXDB_DATABASE").ok()?;
        info!("InfluxDB 3 writer initialised → {url}  database={database}");
        Some(Arc::new(Self {
            http: Client::new(),
            url,
            token,
            database,
        }))
    }

    // ── Write ─────────────────────────────────────────────────────────────────

    /// Write all module states from a node data message using InfluxDB line protocol.
    /// Measurement = module name; tags = mesh_id, node_id, module_type.
    pub async fn write_node_data(&self, data: &NodeData) {
        let lines = build_line_protocol(data);
        if lines.is_empty() {
            return;
        }

        let url = format!("{}/api/v3/write_lp?db={}", self.url, self.database);
        match self
            .http
            .post(&url)
            .header("Authorization", format!("Bearer {}", self.token))
            .header("Content-Type", "text/plain; charset=utf-8")
            .body(lines)
            .send()
            .await
        {
            Ok(resp) if resp.status().is_success() => {}
            Ok(resp) => {
                let status = resp.status();
                let body = resp.text().await.unwrap_or_default();
                error!("InfluxDB write error {status}: {body}");
            }
            Err(e) => error!("InfluxDB write request failed: {e}"),
        }
    }

    // ── Query ────────────────────────────────────────────────────────────────

    /// List all measurement (table) names in the database.
    pub async fn list_measurements(&self) -> anyhow::Result<Vec<String>> {
        let rows = self.run_sql("SHOW TABLES").await?;
        let names: Vec<String> = rows
            .iter()
            .filter_map(|row| {
                row.get("table_name")
                    .or_else(|| row.get("name"))
                    .and_then(|v| v.as_str())
                    .map(String::from)
            })
            .collect();
        Ok(names)
    }

    /// Query historical data for a specific measurement (module) of a node.
    /// Returns rows sorted by time ascending, ready for chart rendering.
    pub async fn query_measurement_history(
        &self,
        mesh_id: &str,
        node_id: &str,
        measurement: &str,
        range_minutes: u64,
    ) -> anyhow::Result<Vec<serde_json::Value>> {
        validate_sql_param(mesh_id)?;
        validate_sql_param(node_id)?;
        validate_sql_param(measurement)?;

        let sql = format!(
            r#"SELECT * FROM "{measurement}" WHERE mesh_id = '{mesh_id}' AND node_id = '{node_id}' AND time >= now() - interval '{range_minutes} minutes' ORDER BY time ASC"#,
            measurement = escape_sql_ident(measurement),
            mesh_id = escape_sql_literal(mesh_id),
            node_id = escape_sql_literal(node_id),
        );

        self.run_sql(&sql).await
    }

    /// Run any SQL query and return the result as a Vec of JSON objects.
    pub async fn run_sql(&self, sql: &str) -> anyhow::Result<Vec<serde_json::Value>> {
        let url = format!("{}/api/v3/query_sql", self.url);
        let body = serde_json::json!({
            "db": self.database,
            "q": sql,
            "format": "json",
        });

        let resp = self
            .http
            .post(&url)
            .header("Authorization", format!("Bearer {}", self.token))
            .json(&body)
            .send()
            .await?;

        if !resp.status().is_success() {
            let status = resp.status();
            let text = resp.text().await.unwrap_or_default();
            anyhow::bail!("InfluxDB query error {status}: {text}");
        }

        let rows: Vec<serde_json::Value> = resp.json().await?;
        Ok(rows)
    }
}

// ── SQL safety helpers ──────────────────────────────────────────────────────

fn validate_sql_param(s: &str) -> anyhow::Result<()> {
    anyhow::ensure!(
        !s.is_empty() && s.len() <= 128,
        "parameter length out of range"
    );
    anyhow::ensure!(
        s.chars()
            .all(|c| c.is_alphanumeric() || matches!(c, '_' | '-' | '.')),
        "parameter contains invalid characters: {s}"
    );
    Ok(())
}

/// Escape double quotes inside a SQL identifier (table/column name).
fn escape_sql_ident(s: &str) -> String {
    s.replace('"', "\"\"")
}

/// Escape single quotes inside a SQL string literal.
fn escape_sql_literal(s: &str) -> String {
    s.replace('\'', "''")
}

// ── Line-protocol builder ────────────────────────────────────────────────────

/// Convert a `NodeData` message into InfluxDB line protocol lines (one per module).
fn build_line_protocol(data: &NodeData) -> String {
    let mut lines = String::new();

    for module in &data.modules {
        let measurement = escape_lp_key(&module.name);
        let tags = format!(
            "mesh_id={},node_id={},module_type={}",
            escape_lp_key(&data.mesh_id),
            escape_lp_key(&data.node_id),
            escape_lp_key(&module.module_type),
        );

        let mut fields = String::new();
        if let serde_json::Value::Object(map) = &module.state {
            for (k, v) in map {
                let key = escape_lp_key(k);
                let field_str = match v {
                    serde_json::Value::Number(n) => {
                        if let Some(f) = n.as_f64() {
                            Some(format!("{key}={f}"))
                        } else {
                            None
                        }
                    }
                    serde_json::Value::Bool(b) => Some(format!("{key}={b}")),
                    serde_json::Value::String(s) => {
                        Some(format!("{key}=\"{}\"", escape_lp_str(s)))
                    }
                    _ => None,
                };
                if let Some(fs) = field_str {
                    if !fields.is_empty() {
                        fields.push(',');
                    }
                    fields.push_str(&fs);
                }
            }
        }

        if fields.is_empty() {
            continue;
        }

        lines.push_str(&format!("{measurement},{tags} {fields}\n"));
    }

    lines
}

fn escape_lp_key(s: &str) -> String {
    s.replace(' ', "\\ ")
        .replace(',', "\\,")
        .replace('=', "\\=")
}

fn escape_lp_str(s: &str) -> String {
    s.replace('\\', "\\\\").replace('"', "\\\"")
}
