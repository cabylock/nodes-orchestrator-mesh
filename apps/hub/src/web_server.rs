use esp_idf_svc::http::server::{Configuration, EspHttpServer};
use esp_idf_svc::http::Method;
use esp_idf_svc::io::Write;
use log::info;
use std::sync::{Arc, Mutex};

use crate::config::HubConfig;

const HTML_SETUP: &str = r#"
<!DOCTYPE html>
<html>
<head>
    <title>ESP-MESH Hub Setup</title>
    <style>
        body { font-family: sans-serif; max-width: 400px; margin: 40px auto; padding: 20px; text-align: center;}
        input { display: block; width: 100%; margin-bottom: 15px; padding: 10px; box-sizing: border-box; }
        button { background-color: #4CAF50; color: white; padding: 15px; border: none; width: 100%; cursor: pointer; }
    </style>
</head>
<body>
    <h2>ESP-MESH Gateway Setup</h2>
    <form action="/save" method="post">
        <label>Router SSID (for Internet)</label>
        <input type="text" name="wi_fi_ssid" required />
        <label>Router Password</label>
        <input type="password" name="wi_fi_pass" required />
        
        <hr>
        
        <label>Mesh Router AP SSID (for Nodes)</label>
        <input type="text" name="mesh_router_ssid" required />
        <label>Mesh Router AP Password</label>
        <input type="password" name="mesh_router_pass" required />
        
        <label>Mesh ID (6 hex bytes, e.g. 777777777777)</label>
        <input type="text" name="mesh_id" value="777777777777" required />
        
        <hr>
        
        <label>MQTT Broker URL</label>
        <input type="text" name="mqtt_broker_url" placeholder="mqtt://192.168.1.100:1883" required />
        
        <button type="submit">Save & Reboot</button>
    </form>
</body>
</html>
"#;

fn http_config() -> Configuration {
    let mut cfg = Configuration::default();
    cfg.stack_size = 10240;
    cfg.max_open_sockets = 4;
    cfg.max_resp_headers = 16;
    cfg
}

pub fn start_setup_server(
    saved_config: Arc<Mutex<Option<HubConfig>>>,
) -> anyhow::Result<EspHttpServer<'static>> {
    let mut server = EspHttpServer::new(&http_config())?;

    server.fn_handler("/", Method::Get, |request| {
        let mut response = request.into_ok_response()?;
        response.write_all(HTML_SETUP.as_bytes())?;
        Ok::<(), anyhow::Error>(())
    })?;

    server.fn_handler("/save", Method::Post, move |mut request| {
        let mut buf = [0u8; 1024];
        let bytes_read = request.read(&mut buf)?;
        let body = std::str::from_utf8(&buf[..bytes_read]).unwrap_or("");

        let mut parsed_config = HubConfig {
            wi_fi_ssid: String::new(),
            wi_fi_pass: String::new(),
            mesh_router_ssid: String::new(),
            mesh_router_pass: String::new(),
            mesh_id: String::new(),
            mqtt_broker_url: String::new(),
        };

        for (k, v) in form_urlencoded::parse(body.as_bytes()) {
            match k.as_ref() {
                "wi_fi_ssid" => parsed_config.wi_fi_ssid = v.into_owned(),
                "wi_fi_pass" => parsed_config.wi_fi_pass = v.into_owned(),
                "mesh_router_ssid" => parsed_config.mesh_router_ssid = v.into_owned(),
                "mesh_router_pass" => parsed_config.mesh_router_pass = v.into_owned(),
                "mesh_id" => parsed_config.mesh_id = v.into_owned(),
                "mqtt_broker_url" => parsed_config.mqtt_broker_url = v.into_owned(),
                _ => {}
            }
        }

        info!("Received new config: {:?}", parsed_config);

        if let Ok(mut lock) = saved_config.lock() {
            *lock = Some(parsed_config);
        }

        let mut response = request.into_ok_response()?;
        response.write_all(b"Configuration saved. The device will now reboot...")?;

        Ok::<(), anyhow::Error>(())
    })?;

    Ok(server)
}

/// Status page for Gateway Mode (mesh_id, config summary). Runs ~30s then server is dropped.
pub fn start_status_server(config: &HubConfig) -> anyhow::Result<EspHttpServer<'static>> {
    let mesh_id = config.mesh_id.clone();
    let mesh_ssid = config.mesh_router_ssid.clone();
    let mqtt_url = config.mqtt_broker_url.clone();

    let html = format!(
        r#"<!DOCTYPE html>
<html>
<head><title>Hub Status</title>
<style>body{{font-family:sans-serif;max-width:400px;margin:40px auto;padding:20px;}}
code{{background:#eee;padding:2px 6px;}} p{{margin:12px 0;}}</style>
</head>
<body>
<h2>ESP-MESH Hub Status</h2>
<p><b>Mesh ID:</b> <code>{mesh_id}</code></p>
<p><b>Mesh AP SSID</b> (for nodes): <code>{mesh_ssid}</code></p>
<p><b>MQTT:</b> <code>{mqtt_url}</code></p>
<p><small>Web view active ~30s. Use for node setup.</small></p>
</body>
</html>"#
    );

    let mut server = EspHttpServer::new(&http_config())?;
    server.fn_handler("/", Method::Get, move |request| {
        let mut response = request.into_ok_response()?;
        response.write_all(html.as_bytes())?;
        Ok::<(), anyhow::Error>(())
    })?;

    Ok(server)
}
