#pragma once

#include "node_config.h"

/* Initialise ESP-WIFI-MESH as MESH_LEAF (MESH_TOPO_TREE),
 * then launch mesh_tx_task and mesh_rx_task. */
void mesh_handler_start(const node_config_t *cfg);
