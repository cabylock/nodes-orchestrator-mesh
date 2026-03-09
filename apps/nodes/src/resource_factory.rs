use std::collections::HashMap;

use common::config::ResourceRequest;
use common::resource::{GpioResource, Resource, ResourceType};
use esp_idf_hal::gpio::{AnyIOPin, IOPin, PinDriver, Pins};

pub struct ResourceFactory {
    gpio_pins: HashMap<i32, AnyIOPin>,
}

/// Helper macro to move all pins from `Pins` into a HashMap<i32, AnyIOPin>.
macro_rules! insert_pins {
    ($map:expr, $pins:expr, $($pin_field:ident => $num:expr),* $(,)?) => {
        $( $map.insert($num, $pins.$pin_field.downgrade()); )*
    };
}

impl ResourceFactory {
    pub fn new(pins: Pins) -> Self {
        let mut gpio_pins = HashMap::new();
        insert_pins!(gpio_pins, pins,
            gpio0 => 0,
            gpio1 => 1,
            gpio2 => 2,
            gpio3 => 3,
            gpio4 => 4,
            gpio5 => 5,
            gpio6 => 6,
            gpio7 => 7,
            gpio8 => 8,
            gpio9 => 9,
            gpio10 => 10,
            gpio11 => 11,
            gpio12 => 12,
            gpio13 => 13,
            gpio14 => 14,
            gpio15 => 15,
            gpio16 => 16,
            gpio17 => 17,
            gpio18 => 18,
            gpio19 => 19,
            gpio20 => 20,
            gpio21 => 21,
            gpio26 => 26,
            gpio27 => 27,
            gpio28 => 28,
            gpio29 => 29,
            gpio30 => 30,
            gpio31 => 31,
            gpio32 => 32,
            gpio33 => 33,
            gpio34 => 34,
            gpio35 => 35,
            gpio36 => 36,
            gpio37 => 37,
            gpio38 => 38,
            gpio39 => 39,
            gpio40 => 40,
            gpio41 => 41,
            gpio42 => 42,
            gpio43 => 43,
            gpio44 => 44,
            gpio45 => 45,
            gpio46 => 46,
            gpio47 => 47,
            gpio48 => 48,
        );
        ResourceFactory { gpio_pins }
    }

    /// Take a GPIO pin by number and create a PinDriver for it.
    fn take_gpio(&mut self, pin_num: i32) -> Result<GpioResource, String> {
        let pin = self.gpio_pins.remove(&pin_num).ok_or_else(|| {
            format!(
                "GPIO pin {} not available (already used or invalid)",
                pin_num
            )
        })?;
        let driver = PinDriver::input_output(pin)
            .map_err(|e| format!("Failed to create PinDriver for pin {}: {:?}", pin_num, e))?;
        Ok(GpioResource { pin: driver })
    }

    /// Create all resources described by a list of ResourceRequests.
    pub fn create(&mut self, requests: &[ResourceRequest]) -> Result<Vec<Resource>, String> {
        let mut resources = Vec::new();
        for req in requests {
            match req.resource_type {
                ResourceType::Gpio => {
                    for &pin_num in &req.values {
                        let gpio_res = self.take_gpio(pin_num)?;
                        resources.push(Resource::Gpio(gpio_res));
                    }
                }
            }
        }
        Ok(resources)
    }
}
