use crate::config::HubConfig;
use esp_idf_sys::*;
use log::info;
use std::ffi::{c_void, CString};
use std::ptr;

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
