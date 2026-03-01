use esp_idf_hal::gpio::{AnyIOPin, InputOutput, PinDriver};

#[derive(Debug, Clone, PartialEq, Eq, Hash, serde::Serialize, serde::Deserialize)]
pub enum ResourceType {
    Gpio,
}

pub struct GpioResource {
    pub pin: PinDriver<'static, AnyIOPin, InputOutput>,
}

pub enum Resource {
    Gpio(GpioResource),
}
