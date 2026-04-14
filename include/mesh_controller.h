#include <esp_mesh.h>
#include <esp_log.h>
#include <esp_mac.h>

void mesh_event_handler(void *arg,
                               esp_event_base_t event_base,
                               int32_t event_id,
                               void *event_data);
void mesh_rx_task(void *arg);
void mesh_tx_root(uint8_t *data, size_t len);
void mesh_tx_broadcast(uint8_t *data, size_t len);