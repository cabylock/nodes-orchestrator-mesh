//! LED trạng thái: GPIO2 (LED có sẵn trên nhiều board) hoặc GPIO48 RGB (ESP32-S3-DevKitC).
//! Gateway=nhấp chậm, Setup=nhấp nhanh, Web=sáng liên tục.

use esp_idf_hal::delay::FreeRtos;
use esp_idf_sys::{gpio_config, gpio_config_t, gpio_set_level};

// GPIO2: LED đơn. ESP32 thường có LED trên GPIO2.
// ESP32-S3-DevKitC có RGB trên GPIO48 (WS2812) - cần lắp LED ngoài GPIO2 hoặc đổi chân.
const LED_GPIO: i32 = 2;

#[derive(Debug, Clone, Copy, PartialEq)]
pub enum LedMode {
    Gateway,  // Nhấp chậm ~1s
    Setup,    // Nhấp nhanh ~200ms
    WebActive, // Sáng liên tục
}

pub struct StatusLed {
    tick: u32,
}

impl StatusLed {
    pub fn new() -> Result<Self, esp_idf_sys::EspError> {
        unsafe {
            let cfg = gpio_config_t {
                pin_bit_mask: 1u64 << LED_GPIO,
                mode: esp_idf_sys::gpio_mode_t_GPIO_MODE_OUTPUT,
                pull_up_en: esp_idf_sys::gpio_pullup_t_GPIO_PULLUP_DISABLE,
                pull_down_en: esp_idf_sys::gpio_pulldown_t_GPIO_PULLDOWN_DISABLE,
                intr_type: esp_idf_sys::gpio_int_type_t_GPIO_INTR_DISABLE,
            };
            gpio_config(&cfg);
        }
        Ok(Self { tick: 0 })
    }

    /// Gọi mỗi ~100ms. Cập nhật LED theo mode.
    pub fn tick(&mut self, mode: LedMode) {
        self.tick = self.tick.wrapping_add(1);

        let level = match mode {
            LedMode::WebActive => 1, // Sáng liên tục
            LedMode::Gateway => {
                // Nhấp chậm: 10 tick on, 10 tick off (2s chu kỳ)
                (self.tick / 10) % 2
            }
            LedMode::Setup => {
                // Nhấp nhanh: 2 tick on, 2 tick off (400ms chu kỳ)
                (self.tick / 2) % 2
            }
        };

        unsafe {
            gpio_set_level(LED_GPIO as _, level);
        }
    }

    /// Bật/tắt LED trực tiếp (dùng khi block, ví dụ web 30s).
    pub fn set_on(&self, on: bool) {
        unsafe {
            gpio_set_level(LED_GPIO as _, if on { 1 } else { 0 });
        }
    }
}
