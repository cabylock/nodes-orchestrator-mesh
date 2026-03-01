# Smart Home Nodes Orchestrator


Designed to be modular and scalable — easily add new nodes and modules. Includes a central hub, MQTT broker for communication, and a web dashboard for control.

## Prerequisites

- Rust
- ESP32 s3 for hub 
- supported esp mesh ESP32  nodes
- MQTT Broker

## Architecture

```
                ┌──────────────────┐
                │   Web Server     │  ← PC / Server    ->  save to influxdb 
                │  (Control Plane) │
                └────────┬─────────┘
                         │
                    MQTT Broker
                         │
                  ┌──────┴──────┐
                  │ Hub (ESP32) │
                  │  (Gateway)  │
                  └──────┬──────┘
                         │
                     ESP-MESH
                         │
        ┌────────────┬────────────┬────────────┐
        │            │            │            │
     Node A       Node B       Node C       Node D
      ESP32        ESP32        ESP32        ESP32
        │            │            │            │
     Modules      Modules      Modules      Modules
    (bulb,fan…)  (bulb,fan…)  (bulb,fan…)  (bulb,fan…)
```

Node : run with esp-mesh, collect data from modules and send hub

 Hub : gateway, collect data from nodes and send to mqtt broker

 Dashboard: receive data from mqtt broker and display it

## MQTT Topic Structure

Topics follow `{mesh_id}/{node_id}/{suffix}` format. Hub is a special node with id `hub`.

| Topic | Direction | Description |
|---|---|---|
| `{mesh_id}/hub/status` | Hub → Broker | Hub online/offline (LWT) |
| `{mesh_id}/{node_id}/status` | Hub → Broker | Node online/offline |
| `{mesh_id}/{node_id}/data` | Hub → Broker | Node module data (JSON) |
| `{mesh_id}/{node_id}/cmd` | Dashboard → Broker → Hub | Commands to a node |

## Running the Dashboard

Dashboard is a standalone Rust project (not part of the ESP32 workspace) that runs on PC/Server.

```bash
# Start an MQTT broker (e.g. Mosquitto)
mosquitto -c /etc/mosquitto/mosquitto.conf

# Run dashboard (default: localhost:1883)
make dashboard-run

# Or with custom broker — configure in dashboard/.env
cd dashboard && cargo run
```

Open http://localhost:3000 in your browser.

## Flow
Command:
Dashboard → MQTT → Hub → Node

Data collection:
Node → Hub → MQTT → Dashboard

