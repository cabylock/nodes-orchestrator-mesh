use crate::command::*;

pub type Result<T> = std::result::Result<T, String>;

#[derive(Debug, Clone, PartialEq, Eq, Hash, serde::Serialize, serde::Deserialize)]
pub enum ModuleType {
    Gpio,
}

pub enum ModuleCommand {
    Gpio(GpioCommand),
}

pub enum ModuleEvent {
    Command(ModuleCommand),
}

pub trait Module {
    fn name(&self) -> &str;

    fn run(&mut self);

    fn shutdown(&mut self) -> Result<()>;

    fn sub_event(&mut self, _event: &ModuleEvent) -> Result<Option<String>>;
}
