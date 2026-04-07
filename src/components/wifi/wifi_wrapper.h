#pragma once

#include "esp_wifi.h"
#include <stdbool.h>

typedef enum {
    WL_IDLE_STATUS = 0,
    WL_NO_SSID_AVAIL,
    WL_CONNECTED,
    WL_CONNECT_FAILED,
    WL_DISCONNECTED,
} wl_status_t;

void wifi_init_sta(const char *ssid, const char *pass);
wl_status_t wifi_status(void);
bool wifi_wait_connected(uint32_t timeout_ms);
