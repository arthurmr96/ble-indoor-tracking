# Software Components

## Gateway Firmware (C++ / PlatformIO)

Each ESP32 runs a C++ firmware (Arduino framework via PlatformIO) that:

1. Connects to the local WiFi network
2. Connects to the MQTT broker
3. Continuously scans for BLE advertisements in passive mode
4. Filters only UUIDs belonging to this project
5. Groups readings per time window (1s)
6. Calculates average RSSI per tag within the window
7. Publishes to the MQTT broker

**PlatformIO dependencies:**
- `ESP32 BLE Arduino` — passive beacon scanning
- `knolleary/pubsubclient` — lightweight MQTT client
- `bblanchon/ArduinoJson` — payload serialization

**Published MQTT topic:**
```
location/gateway/{gateway_id}/scan
```

**Payload:**
```json
{
  "gateway_id": "gw-01",
  "timestamp": "2026-05-19T14:32:00.123Z",
  "readings": [
    { "tag_mac": "AA:BB:CC:DD:EE:01", "minor": 1, "rssi": -62, "samples": 5 },
    { "tag_mac": "AA:BB:CC:DD:EE:02", "minor": 2, "rssi": -78, "samples": 3 }
  ]
}
```

---

## MQTT Broker (Mosquitto)

Installed on the local server. Minimal configuration for prototype (no authentication).

**Topics:**
```
location/gateway/{gateway_id}/scan   → published by gateways
location/tags/{tag_minor}/position   → published by backend (optional fanout)
```

---

## Backend (NestJS)

**Modules:**

| Module | Responsibility |
|---|---|
| `MqttModule` | Broker connection, subscribe to gateway topics |
| `PositioningModule` | Receives RSSI readings, runs positioning algorithm, emits computed position |
| `TagsModule` | CRUD for tags (provider registry) |
| `GatewaysModule` | CRUD for gateways (X,Y coordinates on map) |
| `PositionsModule` | Position history persistence |
| `WebSocketModule` | WebSocket gateway (socket.io) for the frontend |
| `ReportsModule` | Analytics aggregations and heatmap |

**Main REST endpoints:**
```
GET    /tags                  → list all tags/providers
POST   /tags                  → register a tag
GET    /gateways              → list gateways with coordinates
POST   /gateways              → register a gateway
GET    /positions/current     → current position of all tags
GET    /positions/history     → history with filters (tag, period)
GET    /reports/heatmap       → heat data by zone
GET    /reports/time-in-zone  → time per provider per zone
```

**WebSocket events:**
```
positions:update  → emitted each calculation cycle with all current positions
tag:alert         → emitted when a tag leaves a configured zone
```

---

## Frontend (Next.js)

**Pages:**

| Route | Description |
|---|---|
| `/` | Real-time 2D map with plotted tags |
| `/tags` | Service provider management |
| `/gateways` | Gateway configuration and map |
| `/reports` | Reports: heatmap, time-in-zone, history |

**Main components:**
- `<FloorMap />` — renders SVG/PNG map, positions fixed gateways
- `<TagMarker />` — animated tag marker with provider name
- `<Heatmap />` — heat overlay on top of the map
- `<PresenceTable />` — provider table with last known position and status

**Key dependencies:**
- `socket.io-client` for WebSocket
- `react-konva` for map rendering (Canvas API wrapper)
- `recharts` for report charts
