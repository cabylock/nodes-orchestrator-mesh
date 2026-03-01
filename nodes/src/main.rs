use common::module::Module;
use esp_idf_hal::peripherals::Peripherals;
use std::collections::HashMap;


mod module_factory;
mod nvs_factory;
mod resource_factory;

use esp_idf_svc::nvs::EspDefaultNvsPartition;
use module_factory::ModuleFactory;
use nvs_factory::NvsFactory;
use resource_factory::ResourceFactory;

fn main() {
    esp_idf_sys::link_patches();
    println!("Starting node...");

    let peripherals = Peripherals::take().unwrap();
    let mut resource_factory = ResourceFactory::new(peripherals.pins);

    // Initialize NVS
    let nvs_default_partition = EspDefaultNvsPartition::take().unwrap();
    let mut nvs_factory = NvsFactory::new(nvs_default_partition).unwrap();

    // ── Module configs (loaded from NVS ) ──────────
    let entries = match nvs_factory.load_entries() {
        Ok(Some(loaded)) => {
            println!("Loaded config from NVS.");
            loaded
        }
        Ok(None) => {
            println!("No config found in NVS.");
            Vec::new()
        }
        Err(e) => {
            println!("Failed to load config from NVS: {}", e);
            Vec::new()
        }
    };

    // ── Create all instances from config ─────────────────────────────────
    let mut registry: HashMap<String, Box<dyn Module>> = HashMap::new();

    for entry in entries {
        let module = ModuleFactory::create(entry, &mut resource_factory).unwrap();
        registry.insert(module.name().to_string(), module);
    }

    loop {
        for module in registry.values_mut() {
            module.run();
        }
    }

    // ── Use modules by name ──────────────────────────────────────────────
}
