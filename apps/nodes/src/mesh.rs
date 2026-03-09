//! ESP-Mesh leaf node: connect to hub, send data, receive commands.
//! Requires NodeConfig with mesh_router_ssid, mesh_router_pass, mesh_id, node_id.

use crate::config::NodeConfig;
use crate::data_sender::BufferDataSender;
use esp_idf_sys::*;
use log::info;
use std::ffi::{c_void, CString};
use std::ptr;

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
    info!("Mesh event id: {}", event_id);
    if event_id == mesh_event_id_t_MESH_EVENT_PARENT_CONNECTED as i32 {
        info!("MESH_EVENT_PARENT_CONNECTED - leaf joined mesh");
    }
}

/// Start mesh as leaf node. Connects to hub's mesh AP.
pub fn start_mesh_leaf(config: &NodeConfig) {
    info!("Initializing ESP-MESH as LEAF node...");

    unsafe {
        esp_netif_init();
        esp_mesh_init();

        esp_event_handler_register(
            MESH_EVENT,
            ESP_EVENT_ANY_ID,
            Some(mesh_event_handler),
            ptr::null_mut(),
        );

        let mut mesh_cfg: mesh_cfg_t = std::mem::zeroed();
        mesh_cfg.crypto_funcs = ptr::null();

        let mesh_id = parse_mesh_id(&config.mesh_id);
        std::ptr::copy_nonoverlapping(mesh_id.as_ptr(), mesh_cfg.mesh_id.addr.as_mut_ptr(), 6);

        // Router = mesh AP (hub's mesh_router_ssid)
        let ssid_cstr = CString::new(config.mesh_router_ssid.as_str()).unwrap();
        let pass_cstr = CString::new(config.mesh_router_pass.as_str()).unwrap();
        std::ptr::copy_nonoverlapping(
            ssid_cstr.as_ptr() as *const u8,
            mesh_cfg.router.ssid.as_mut_ptr(),
            ssid_cstr.as_bytes().len().min(32),
        );
        std::ptr::copy_nonoverlapping(
            pass_cstr.as_ptr() as *const u8,
            mesh_cfg.router.password.as_mut_ptr(),
            pass_cstr.as_bytes().len().min(64),
        );

        esp_mesh_set_config(&mesh_cfg);
        esp_mesh_set_topology(esp_mesh_topology_t_MESH_TOPO_TREE);
        esp_mesh_set_type(mesh_type_t_MESH_LEAF);
        esp_mesh_start();
        info!("ESP-MESH started as LEAF node");
    }
}

/// Send NodeData JSON to root (hub). to=NULL means root.
pub fn send_to_root(payload: &str) -> bool {
    let bytes = payload.as_bytes();
    unsafe {
        let mut data = mesh_data_t {
            data: bytes.as_ptr() as *mut u8,
            size: bytes.len() as u16,
            proto: mesh_proto_t_MESH_PROTO_BIN,
            tos: mesh_tos_t_MESH_TOS_P2P,
        };
        let err = esp_mesh_send(ptr::null(), &data, 0, ptr::null(), 0);
        err == esp_err_t_ESP_OK
    }
}

/// Receive command from hub (targeted to self). Returns payload when data available.
pub fn recv_command() -> Option<String> {
    unsafe {
        let mut pending = mesh_rx_pending_t { toDS: 0, toSelf: 0 };
        esp_mesh_get_rx_pending(&mut pending);
        if pending.toSelf == 0 {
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
        let mut flag: i32 = 0;
        let err = esp_mesh_recv(&mut from, &mut data, 0, &mut flag, ptr::null_mut(), 0);
        if err != esp_err_t_ESP_OK {
            return None;
        }
        if !data.data.is_null() && data.size > 0 {
            let slice = std::slice::from_raw_parts(data.data, data.size as usize);
            Some(String::from_utf8_lossy(slice).to_string())
        } else {
            None
        }
    }
}
