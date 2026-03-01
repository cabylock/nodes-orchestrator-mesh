use esp_idf_svc::wifi::{EspWifi, AccessPointConfiguration, ClientConfiguration, Configuration, AuthMethod};
use esp_idf_svc::nvs::EspDefaultNvsPartition;
use esp_idf_svc::eventloop::EspSystemEventLoop;
use esp_idf_hal::modem::Modem;
use log::info;
use crate::config::HubConfig;

pub struct WifiManager<'a> {
    wifi: EspWifi<'a>,
}

impl<'a> WifiManager<'a> {
    pub fn new(
        modem: Modem,
        sys_loop: EspSystemEventLoop,
        nvs: EspDefaultNvsPartition,
    ) -> anyhow::Result<Self> {
        let wifi = EspWifi::new(modem, sys_loop, Some(nvs))?;
        Ok(Self { wifi })
    }

    pub fn start_ap_mode(&mut self, ssid: &str) -> anyhow::Result<()> {
        let ap_config = AccessPointConfiguration {
            ssid: ssid.try_into().unwrap(),
            auth_method: AuthMethod::None,
            ..Default::default()
        };
        
        self.wifi.set_configuration(&Configuration::AccessPoint(ap_config))?;
        self.wifi.start()?;
        
        info!("WiFi started in AP mode. Connect to SSID: {}", ssid);
        Ok(())
    }

    pub fn start_ap_sta_mode(&mut self, config: &HubConfig) -> anyhow::Result<()> {
        let ap_config = AccessPointConfiguration {
            ssid: config.mesh_router_ssid.as_str().try_into().unwrap(),
            password: config.mesh_router_pass.as_str().try_into().unwrap(),
            ..Default::default()
        };
        
        let sta_config = ClientConfiguration {
            ssid: config.wi_fi_ssid.as_str().try_into().unwrap(),
            password: config.wi_fi_pass.as_str().try_into().unwrap(),
            ..Default::default()
        };
        
        self.wifi.set_configuration(&Configuration::Mixed(sta_config, ap_config))?;
        
        self.wifi.start()?;
        self.wifi.connect()?;
        
        info!("WiFi started in AP+STA mode. Connected to {}", config.wi_fi_ssid);
        Ok(())
    }

    // Prevents EspWifi from dropping when going out of scope if needed.
    // In our case, we will likely keep WifiManager alive in main.
}
