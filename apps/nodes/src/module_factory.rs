use common::config::{ModuleConfig, ModuleEntry};
use common::data_sender::DataSender;
use common::module::{Module, ModuleType};
use common::resource::Resource;
use mod_gpio::GpioModule;
use std::sync::Arc;

use crate::resource_factory::ResourceFactory;

pub struct ModuleFactory;

impl ModuleFactory {
    /// Create a module from a ModuleEntry: resolve resources via ResourceFactory, then init.
    pub fn create(
        entry: ModuleEntry,
        resource_factory: &mut ResourceFactory,
        sender: Arc<dyn DataSender>,
    ) -> Result<Box<dyn Module>, String> {
        let resources = resource_factory.create(&entry.resources)?;

        match entry.module_type {
            ModuleType::Gpio => {
                let gpio_resource = resources
                    .into_iter()
                    .find_map(|r| match r {
                        Resource::Gpio(g) => Some(g),
                        #[allow(unreachable_patterns)]
                        _ => None,
                    })
                    .ok_or_else(|| "No GPIO resource found for Gpio module".to_string())?;

                let config = match entry.config {
                    ModuleConfig::Gpio(cfg) => cfg,
                };

                Ok(Box::new(GpioModule::init(config, gpio_resource, sender)))
            }
        }
    }
}
