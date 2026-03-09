use crate::config::HubConfig;
use esp_idf_sys::*;
use log::{info, warn};
use std::collections::HashMap;
use std::ffi::{c_void, CString};
use std::ptr;
use std::sync::Mutex;

/// Maps node_id (from payload) to mesh_addr for command forwarding.
pub static NODE_ADDR_MAP: Mutex<Option<HashMap<String, mesh_addr_t>>> = Mutex::new(None);

fn init_node_addr_map() {
    if NODE_ADDR_MAP.lock().unwrap().is_none() {
        *NODE_ADDR_MAP.lock().unwrap() = Some(HashMap::new());
    }
}

/// Receive data from mesh nodes (toDS) and return (node_id, payload) for MQTT publish.
/// Root uses esp_mesh_recv_toDS to receive packets from leaf nodes.
pub fn recv_node_data() -> Option<(String, String)> {
    init_node_addr_map();
    unsafe {
        let mut pending = mesh_rx_pending_t { toDS: 0, toSelf: 0 };
        esp_mesh_get_rx_pending(&mut pending);
        if pending.toDS == 0 {
            return None;
        }
        let mut data = mesh_data_t {
            data: ptr::null_mut(),
            size: 0,
            proto: mesh_proto_t_MESH_PROTO_BIN,
            tos: mesh_tos_t_MESH_TOS_P2P,
        };
        let mut from = mesh_addr_t {
            addr: [0u8; 6],
            mlen: 0,
        };
        let mut to = mesh_addr_t {
            addr: [0u8; 6],
            mlen: 0,
        };
        let mut flag: i32 = 0;
        let err = esp_mesh_recv_toDS(&mut from, &mut to, &mut data, 0, &mut flag, ptr::null_mut(), 0);
        if err != esp_err_t_ESP_OK {
            warn!("esp_mesh_recv failed: {}", err);
            return None;
        }
        let payload = if !data.data.is_null() && data.size > 0 {
            let slice = std::slice::from_raw_parts(data.data, data.size as usize);
            String::from_utf8_lossy(slice).to_string()
        } else {
            return None;
        };
        // Parse node_id from NodeData JSON
        let node_id = serde_json::from_str::<serde_json::Value>(&payload)
            .ok()
            .and_then(|v| v.get("node_id").and_then(|n| n.as_str()).map(String::from))
            .unwrap_or_else(|| format!("{:02x}{:02x}{:02x}", from.addr[3], from.addr[4], from.addr[5]));
        // Store addr for command forwarding
        if let Ok(mut map) = NODE_ADDR_MAP.lock() {
            if let Some(ref mut m) = *map {
                m.insert(node_id.clone(), from);
            }
        }
        Some((node_id, payload))
    }
}

/// Send command payload to a mesh node by node_id.
pub fn send_to_node(node_id: &str, payload: &str) -> bool {
    let map_guard = NODE_ADDR_MAP.lock().unwrap();
    let map = match map_guard.as_ref() {
        Some(m) => m,
        None => return false,
    };
    let addr = match map.get(node_id) {
        Some(a) => a,
        None => {
            warn!("No mesh addr for node {}", node_id);
            return false;
        }
    };
    let bytes = payload.as_bytes().to_vec();
    unsafe {
        let mut data = mesh_data_t {
            data: bytes.as_ptr() as *mut u8,
            size: bytes.len() as u16,
            proto: mesh_proto_t_MESH_PROTO_BIN,
            tos: mesh_tos_t_MESH_TOS_P2P,
        };
        let err = esp_mesh_send(addr, &data, 0, ptr::null(), 0);
        err == esp_err_t_ESP_OK
    }
}

// Parse a hex string like "777777777777" into a 6-byte array.
fn parse_mesh_id(hex_str: &str) -> [u8; 6] {
    let mut id = [0u8; 6];
    let bytes = hex_str.as_bytes();
    for i in 0..6 {
        if i * 2 + 1 < bytes.len() {
            let chunk = std::str::from_utf8(&bytes[i * 2..i * 2 + 2]).unwrap_or("00");
            id[i] = u8::from_str_radix(chunk, 16).unwrap_or(0);
        }
    }
    id
}

extern "C" fn mesh_event_handler(
    _arg: *mut c_void,
    _event_base: esp_event_base_t,
    event_id: i32,
    _event_data: *mut c_void,
) {
    info!("Mesh event! id: {}", event_id);
    if event_id == mesh_event_id_t_MESH_EVENT_PARENT_CONNECTED as i32 {
        info!("MESH_EVENT_PARENT_CONNECTED");
    } else if event_id == mesh_event_id_t_MESH_EVENT_CHILD_CONNECTED as i32 {
        info!("MESH_EVENT_CHILD_CONNECTED");
    } else if event_id == mesh_event_id_t_MESH_EVENT_ROUTING_TABLE_ADD as i32 {
        info!("MESH_EVENT_ROUTING_TABLE_ADD");
    }
}

pub fn start_mesh_gateway(config: &HubConfig) {
    info!("Initializing ESP-MESH as ROOT Node...");

    unsafe {
        esp_netif_init();

        // Initialize mesh
        esp_mesh_init();

        // Register event handler
        esp_event_handler_register(
            MESH_EVENT,
            ESP_EVENT_ANY_ID,
            Some(mesh_event_handler),
            ptr::null_mut(),
        );

        let mut mesh_cfg: mesh_cfg_t = std::mem::zeroed();
        mesh_cfg.crypto_funcs = ptr::null(); // use default

        // Set MESH ID
        let mesh_id = parse_mesh_id(&config.mesh_id);
        std::ptr::copy_nonoverlapping(mesh_id.as_ptr(), mesh_cfg.mesh_id.addr.as_mut_ptr(), 6);

        // Router (external Wi-Fi) config
        let router_ssid_cstr = CString::new(config.wi_fi_ssid.as_str()).unwrap();
        let router_pass_cstr = CString::new(config.wi_fi_pass.as_str()).unwrap();
        std::ptr::copy_nonoverlapping(
            router_ssid_cstr.as_ptr() as *const u8,
            mesh_cfg.router.ssid.as_mut_ptr(),
            router_ssid_cstr.as_bytes().len(),
        );
        std::ptr::copy_nonoverlapping(
            router_pass_cstr.as_ptr() as *const u8,
            mesh_cfg.router.password.as_mut_ptr(),
            router_pass_cstr.as_bytes().len(),
        );

        // AP setup for mesh children
        let ap_pass_cstr = CString::new(config.mesh_router_pass.as_str()).unwrap();
        std::ptr::copy_nonoverlapping(
            ap_pass_cstr.as_ptr() as *const u8,
            mesh_cfg.mesh_ap.password.as_mut_ptr(),
            ap_pass_cstr.as_bytes().len(),
        );
        mesh_cfg.mesh_ap.max_connection = 6;

        esp_mesh_set_config(&mesh_cfg);

        // Enforce root node topology
        esp_mesh_set_topology(esp_mesh_topology_t_MESH_TOPO_TREE);
        esp_mesh_set_type(mesh_type_t_MESH_ROOT);

        // Start mesh
        esp_mesh_start();
        info!("ESP-MESH started as ROOT node!");
    }
}
