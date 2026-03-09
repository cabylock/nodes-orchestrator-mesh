/// Trait for sending module data (Option 1: inject into modules).
/// Each module receives a DataSender at init and calls send() when it has data.
pub trait DataSender: Send {
    fn send(&self, module_name: &str, module_type: &str, state: &str);
}
