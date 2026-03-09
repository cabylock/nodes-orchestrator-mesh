# Mesh Nodes Orchestrator


## Project Structure

```
nodes-orchestrator-rust/
├── Cargo.toml
├── rust-toolchain.toml
├── apps/
│   ├── dashboard/     # PC/Server — MQTT, InfluxDB, HTTP API
│   ├── hub/           # ESP32 gateway — ESP-Mesh root, MQTT bridge
│   └── nodes/         # ESP32 mesh nodes — collect data from modules
└── crates/
    ├── common/        # Shared types, config (ESP32 + dashboard)
    └── gpio/          # GPIO module (ESP32)
```



## System Architecture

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

## Design System

### Nodes (ESP32)

| Layer | Component | Responsibility |
|-------|-----------|----------------|
| Config | `ConfigManager` | Load/save NodeConfig + module entries from NVS |
| Resources | `ResourceFactory` | Allocate GPIO, pins per module |
| Modules | `ModuleFactory` | Create `Module` instances from config (e.g. `GpioModule`) |
| Runtime | `main` loop | call `module.run()` for each registered module |

- **Module trait** (`common::module`): `name()`, `run()`, `shutdown()`, `sub_event()`
- **Module types**: `Gpio` (extensible via `ModuleFactory`)

- **Module data sending (Option 1)**: Inject `DataSender` to module trait — mỗi module nhận `DataSender` khi init, tự gọi `send()` khi có data.

### Hub (ESP32)

| Layer | Component | Responsibility |
|-------|-----------|----------------|
| Config | `ConfigManager` | Load/save HubConfig (WiFi, mesh, MQTT) from NVS |
| WiFi | `WifiManager` | AP+STA (gateway) or AP-only (setup mode) |
| Mesh | `mesh` | ESP-Mesh root, event handler, routing |
| MQTT | `HubMqttClient` | Publish status/data, subscribe commands, LWT |
| Setup | `web_server` | Captive portal when no config in NVS |

- **Modes**: Gateway (config exists) vs Setup (AP-only, web config)
- **Config**: `wi_fi_ssid`, `mesh_id`, `mqtt_broker_url`, etc.

#### Hub: Button modes (1 nút BOOT, không cần lắp ngoài)

| Mode | Cách vào | Ghi chú |
|------|----------|---------|
| **Reset NVS** | App chạy → **giữ BOOT ~3s** rồi thả | Xóa config → reboot → Setup Mode |
| **Web status** | App chạy → **nhấn ngắn BOOT** (< 3s) rồi thả | Mở web mesh_id ~30s, connect WiFi mesh AP của Hub |
| **Bootloader (UART/USB)** | Giữ **BOOT** → bấm **RESET** (hoặc power-on) | Flash firmware |

**Nút:** BOOT = GPIO0 (có sẵn trên board)

**LED trạng thái (GPIO2):** Nếu board có LED trên GPIO2, hoặc lắp LED ngoài:
| Mode | LED |
|------|-----|
| Gateway | Nhấp chậm (~1s) |
| Setup | Nhấp nhanh (~200ms) |
| Web 30s | Sáng liên tục |

### Dashboard (PC/Server)

| Layer | Component | Responsibility |
|-------|-----------|----------------|
| HTTP | Axum | REST API, static files (SPA) |
| MQTT | `MqttHandler` | Subscribe `+/+/status`, `+/+/data`; publish commands |
| Store | `MeshStore` | In-memory `HashMap<mesh_id, MeshState>` (hub + nodes) | (currently : don't store in memory, just publish to MQTT)
| Persistence | `InfluxWriter` | Write measurements to InfluxDB |
| API | `routes` | `GET /api/meshes`, `POST /api/cmd/...`, `GET /api/history/...` |

- **MeshState**: `hub_online`, `nodes: HashMap<node_id, NodeData>`
- **Frontend**: Mesh tree, node cards, module controls, chart modal

---

## Nạp code (Flash firmware)

### Chuẩn bị
```bash
# Cách 1: Binary sẵn (khuyến nghị, tránh lỗi compile)
cargo install cargo-binstall
cargo binstall cargo-espflash

# Cách 2: Build từ source (nếu binstall không có bản cho platform)
cargo install cargo-espflash --locked
```

### Hub / Nodes (ESP32-S3)
1. **Vào bootloader**: Giữ **BOOT** → bấm **RESET** (hoặc rút/cắm USB)
2. **Build + flash + monitor**:
```bash
# Hub
cd apps/hub && cargo espflash flash --monitor

# Nodes
cd apps/nodes && cargo espflash flash --monitor
```
3. Chọn port nếu có nhiều thiết bị: `--port /dev/ttyUSB0` (Linux) hoặc `COM3` (Windows)

### Dashboard (PC)
Không nạp. Chạy trực tiếp:
```bash
just run dashboard
```

### Lệnh nhanh (Justfile)
```bash
just build hub      # Build hub
just build nodes    # Build nodes
just flash hub      # Nạp hub (giữ BOOT+RESET trước)
just flash nodes    # Nạp nodes
just run dashboard  # Chạy dashboard trên PC
```



