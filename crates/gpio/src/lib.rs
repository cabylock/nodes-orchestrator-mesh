use common::command::*;
use common::config::GpioConfig;
use common::module::*;
use common::resource::*;
use esp_idf_hal::delay::FreeRtos;
use esp_idf_hal::gpio::{AnyIOPin, InputOutput, PinDriver};

pub struct GpioModule {
    config: GpioConfig,
    pin: PinDriver<'static, AnyIOPin, InputOutput>,
}

impl GpioModule {
    pub fn init(config: GpioConfig, resources: GpioResource) -> Self {
        GpioModule {
            config,
            pin: resources.pin,
        }
    }
}

impl Module for GpioModule {
    fn name(&self) -> &str {
        return &self.config.name;
    }

    fn run(&mut self) {
        let _ = self.pin.set_high();
        FreeRtos::delay_ms(100);
        let _ = self
            .pin
            .set_high()
            .map_err(|e| format!("Failed to set pin high on shutdown: {:?}", e));
    }

    fn shutdown(&mut self) -> Result<()> {
        self.pin
            .set_low()
            .map_err(|e| format!("Failed to set pin low on shutdown: {:?}", e))?;
        Ok(())
    }

    fn sub_event(&mut self, event: &ModuleEvent) -> Result<Option<String>> {
        match event {
            ModuleEvent::Command(ModuleCommand::Gpio(cmd)) => match cmd {
                GpioCommand::SetHigh => {
                    self.pin
                        .set_high()
                        .map_err(|e| format!("SetHigh failed: {:?}", e))?;
                    Ok(None)
                }
                GpioCommand::SetLow => {
                    self.pin
                        .set_low()
                        .map_err(|e| format!("SetLow failed: {:?}", e))?;
                    Ok(None)
                }
                GpioCommand::Toggle => {
                    self.pin
                        .toggle()
                        .map_err(|e| format!("Toggle failed: {:?}", e))?;
                    Ok(None)
                }
                GpioCommand::Read => {
                    let level = self.pin.is_high();
                    Ok(Some(format!("{}", level)))
                }
            },
        }
    }
}
