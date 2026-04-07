idf_component_register(SRCS "wifi_wrapper.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES esp_wifi esp_event esp_netif)
