//! Single button (BOOT/GPIO0): short press = Web status 30s, long press (~3s) = Reset NVS
//! Active-low (pull-up, press = GND). Không cần lắp nút ngoài.
//! Poll ~100ms. Long = 30 ticks (~3s).

use esp_idf_hal::delay::FreeRtos;
use esp_idf_sys::{gpio_config, gpio_config_t, gpio_get_level};

const BOOT_GPIO: i32 = 0;
const DEBOUNCE_MS: u32 = 50;
const LONG_PRESS_TICKS: u32 = 30; // 30 * 100ms = 3s

#[derive(Debug, Clone, Copy, PartialEq)]
pub enum ButtonAction {
    ShortPress,
    LongPress,
}

pub struct ButtonHandler {
    press_ticks: Option<u32>,
}

impl ButtonHandler {
    pub fn new() -> Result<Self, esp_idf_sys::EspError> {
        unsafe {
            let cfg = gpio_config_t {
                pin_bit_mask: 1u64 << BOOT_GPIO,
                mode: esp_idf_sys::gpio_mode_t_GPIO_MODE_INPUT,
                pull_up_en: esp_idf_sys::gpio_pullup_t_GPIO_PULLUP_ENABLE,
                pull_down_en: esp_idf_sys::gpio_pulldown_t_GPIO_PULLDOWN_DISABLE,
                intr_type: esp_idf_sys::gpio_int_type_t_GPIO_INTR_DISABLE,
            };
            gpio_config(&cfg);
        }
        Ok(Self { press_ticks: None })
    }

    fn is_pressed(&self) -> bool {
        unsafe { gpio_get_level(BOOT_GPIO as _) == 0 }
    }

    /// Poll button. Returns Some(action) on release. Call every ~100ms.
    pub fn poll(&mut self) -> Option<ButtonAction> {
        let pressed = self.is_pressed();

        if pressed {
            if self.press_ticks.is_none() {
                FreeRtos::delay_ms(DEBOUNCE_MS);
                if self.is_pressed() {
                    self.press_ticks = Some(0);
                }
            } else {
                let ticks = self.press_ticks.unwrap() + 1;
                self.press_ticks = Some(ticks);
            }
            return None;
        }

        // Released
        if let Some(ticks) = self.press_ticks.take() {
            return Some(if ticks >= LONG_PRESS_TICKS {
                ButtonAction::LongPress
            } else {
                ButtonAction::ShortPress
            });
        }

        None
    }
}
