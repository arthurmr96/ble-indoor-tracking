# BLE Indoor Tracking — Technical Documentation

> Open source real-time indoor location system for service providers using Bluetooth Low Energy  
> Version: 1.0 | Status: Active Development

---

## Table of Contents

1. [Overview](#1-overview)
2. [System Architecture](#2-system-architecture)
3. [Hardware](#3-hardware)
4. [Software Components](#4-software-components)
5. [Positioning Algorithm](#5-positioning-algorithm)
6. [Data Flow](#6-data-flow)
7. [Data Structures](#7-data-structures)
8. [Environment Setup](#8-environment-setup)
9. [Implementation Guide by Component](#9-implementation-guide-by-component)
10. [ADRs — Architecture Decision Records](#10-adrs--architecture-decision-records)
11. [Assumptions and Limitations](#11-assumptions-and-limitations)

---

## 1. Overview

### Objective

Build a functional open source prototype of a **real-time indoor location system** for tracking service providers in event venues using BLE (Bluetooth Low Energy) technology.

### Problem it solves

In indoor venues (trade shows, parks, hospitals, arenas), operators have no real-time visibility over where each service provider is. This leads to operational inefficiency, slow response times, and no post-event analytics.

### How it works (summary)

Service providers carry **BLE tags** (beacons) that broadcast continuously. Fixed **BLE gateways** distributed throughout the venue capture those signals and measure signal strength (RSSI). The backend estimates each tag's position based on RSSI from multiple gateways and displays it on a **real-time 2D map** in the frontend.

---

## 2. System Architecture

### Layer Diagram

```
┌─────────────────────────────────────────────────────────────────┐
│                        PHYSICAL LAYER                           │
│                                                                 │
│   [BLE Tag]  [BLE Tag]  [BLE Tag]  [BLE Tag]  [BLE Tag]        │
│      │           │          │          │          │             │
│      └──────── BLE advertising (continuous broadcast) ─────────┘
└───────────────────────────┬─────────────────────────────────────┘
                            │ RSSI scan
┌───────────────────────────▼─────────────────────────────────────┐
│                      CAPTURE LAYER                              │
│                                                                 │
│   [GW-01]    [GW-02]    [GW-03]    [GW-04]    [GW-05]          │
│   ESP32 +    ESP32 +    ESP32 +    ESP32 +    ESP32 +           │
│   BLE        BLE        BLE        BLE        BLE               │
└───────────────────────────┬─────────────────────────────────────┘
                            │ MQTT over WiFi/Ethernet
┌───────────────────────────▼─────────────────────────────────────┐
│                     MESSAGING LAYER                             │
│                                                                 │
│                    [MQTT Broker]                                │
│                   (Mosquitto local)                             │
└───────────────────────────┬─────────────────────────────────────┘
                            │ Subscribe
┌───────────────────────────▼─────────────────────────────────────┐
│                      BACKEND LAYER                              │
│                                                                 │
│   [NestJS API]  ──────────────────  [MongoDB]                  │
│   • MQTT subscriber                 • tags (registry)          │
│   • Positioning engine              • gateways (config)        │
│   • REST API                        • positions (history)      │
│   • WebSocket server                                           │
└───────────────────────────┬─────────────────────────────────────┘
                            │ WebSocket + REST
┌───────────────────────────▼─────────────────────────────────────┐
│                   VISUALIZATION LAYER                           │
│                                                                 │
│                    [Next.js Frontend]                           │
│              • 2D venue map                                     │
│              • Tags plotted in real time                        │
│              • Service provider panel                           │
│              • Reports and heatmaps                             │
└─────────────────────────────────────────────────────────────────┘
```

### Components and responsibilities

| Component | Technology | Responsibility |
|---|---|---|
| BLE Tag | iBeacon (generic) | Broadcast BLE signal with unique UUID |
| BLE Gateway | ESP32 + built-in BLE | Scan tags, publish RSSI via MQTT |
| MQTT Broker | Mosquitto | Route messages between gateways and backend |
| Backend | NestJS (Node.js) | Process RSSI, compute position, persist data, serve WebSocket |
| Database | MongoDB | Persist tags, gateways, positions, and history |
| Frontend | Next.js + React | Display real-time 2D map, reports |

---

## 3. Hardware

### 3.1 BLE Tags

**Type:** Generic iBeacon (Apple iBeacon or Eddystone standard)

| Parameter | Recommended value |
|---|---|
| Protocol | iBeacon |
| Advertising interval | 200–500ms |
| TX Power | 0 dBm (configurable) |
| Identification | Unique UUID per tag + Major/Minor for grouping |
| Power | CR2032 battery (~6 months with continuous advertising) |
| Form factor | Card / wristband / badge |

**Required configuration:**
- Define a project-wide base UUID (e.g., `F7826DA6-4FA2-4E98-8024-BC5B71E0893E`)
- Assign Major as event ID and Minor as provider ID
- Register MAC Address + Minor → provider name in the backend

### 3.2 BLE Gateways

**Base hardware:** ESP32 (e.g., ESP32-WROOM-32 or ESP32-DevKitC)

| Parameter | Value |
|---|---|
| Firmware | Arduino framework (C++) via PlatformIO |
| BLE | Built-in — dual-mode BLE 4.2/5.0 |
| Connectivity | WiFi 802.11 b/g/n 2.4GHz (built-in) |
| Power | USB wall adapter (prototype) or power bank |
| Quantity (prototype) | 4–6 units |

**Placement:**
- Distributed throughout the venue at known positions
- X,Y coordinates registered in the backend relative to the 2D map
- Recommended height: 2–3m from the floor (above line of sight)
- Coverage per gateway: ~15–20m radius in open space, ~8–12m with walls

**Note on ESP32 choice:**
ESP32 was chosen because it is sufficient for the gateway's responsibility: passively scan BLE beacons and publish via MQTT over WiFi. No OS, filesystem, or heavy processing is needed — the firmware is lean and focused.

**Example layout for a 30×20m hall:**
```
(0,20) GW-01                    GW-02 (30,20)
        •─────────────────────────•
        │                         │
        │           venue         │
        │                         │
        •─────────────────────────•
(0,0)  GW-03    GW-04    GW-05   GW-06 (30,0)
                (10,0)   (20,0)
```

### 3.3 Network Infrastructure

| Item | Specification | Qty |
|---|---|---|
| WiFi router | Dual-band, minimum 802.11n | 1 |
| Server (notebook/mini PC) | 8GB RAM, SSD | 1 |

**Dedicated local network:**
- Exclusive SSID for the venue (no external devices)
- Static IP per gateway (e.g., `192.168.1.10x`)
- Fixed IP for the backend server (e.g., `192.168.1.200`)
- MQTT port: 1883 (no TLS for prototype)

---

## 4. Software Components

### 4.1 Gateway Firmware (C++ / PlatformIO)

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

### 4.2 MQTT Broker (Mosquitto)

Installed on the local server. Minimal configuration for prototype (no authentication).

**Topics:**
```
location/gateway/{gateway_id}/scan   → published by gateways
location/tags/{tag_minor}/position   → published by backend (optional fanout)
```

### 4.3 Backend (NestJS)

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

### 4.4 Frontend (Next.js)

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

---

## 5. Positioning Algorithm

### 5.1 RSSI → Estimated Distance

RSSI (Received Signal Strength Indicator) decays with distance according to the log-distance path loss model:

```
d = 10 ^ ((TxPower - RSSI) / (10 * n))
```

Where:
- `TxPower` = RSSI calibrated at 1 meter distance (value from the tag, e.g., -59 dBm)
- `RSSI` = current reading in dBm
- `n` = path loss exponent (2.0 open air; 2.5–3.5 indoor with obstacles)
- `d` = estimated distance in meters

> **Note:** Indoors, RSSI is noisy. Use a sliding window of the last N samples (window of 3–5 readings) before converting to distance.

### 5.2 Weighted Centroid (main algorithm)

With estimated distances from each gateway that sees the tag, position is computed as a weighted average by the inverse of distance squared:

```
weight_i = 1 / d_i²

X = Σ(weight_i × X_gateway_i) / Σ(weight_i)
Y = Σ(weight_i × Y_gateway_i) / Σ(weight_i)
```

**Rules:**
- Use only gateways that read the tag within the last **3 seconds**
- Minimum **2 gateways** to compute; if only 1, use approximate gateway position with an uncertainty radius
- If no gateway saw the tag in the last **10 seconds**, mark as "out of range"

**Pseudocode:**
```typescript
function calculatePosition(readings: GatewayReading[]): Position {
  const recent = readings.filter(r => age(r.timestamp) < 3000);
  if (recent.length === 0) return { status: 'out_of_range' };
  if (recent.length === 1) return approximateFromGateway(recent[0]);

  let sumWeight = 0, weightedX = 0, weightedY = 0;

  for (const r of recent) {
    const dist = rssiToDistance(r.rssi, r.gateway.txPower);
    const weight = 1 / (dist * dist);
    weightedX += weight * r.gateway.x;
    weightedY += weight * r.gateway.y;
    sumWeight += weight;
  }

  return {
    x: weightedX / sumWeight,
    y: weightedY / sumWeight,
    accuracy: estimateAccuracy(recent),
    status: 'active'
  };
}
```

### 5.3 Expected Accuracy

| Condition | Estimated accuracy |
|---|---|
| 3+ gateways, clear line of sight | 3–8m |
| 2 gateways, with obstacles | 8–15m |
| 1 gateway (approximate zone) | 15–25m |
| Environment with many reflective surfaces | ~30% degradation |

## 5.4 Crowd Shadowing Mitigation

In high-traffic environments, RSSI suffers additional degradation not modeled by the standard path loss formula. The human body (60–70% water) attenuates 2.4 GHz signals by 3–6 dB per body in the line of sight. This attenuation is **asymmetric** across gateways (depends on which bodies are in each GW's line of sight) and **transient** (changes in seconds as people move).

### 5.4.1 Physical impact

| People density | Extra attenuation | Distance error multiplier |
|---|---|---|
| Sparse (<1 person/m²) | +2–4 dB | 1.2–1.5× |
| Medium (2–3 people/m²) | +5–10 dB | 1.8–2.5× |
| Dense (4+ people/m²) | +10–15 dB | 2.5–4× |

With `n = 2.5` and 10 dB of shadowing, the computed distance is ~2.5× larger than the real distance, biasing the weighted centroid result.

### 5.4.2 Median in the smoothing window

Replace mean with **median** in the RSSI smoothing window. Bodies cause transient RSSI drops; median discards those outliers.

```typescript
function median(values: number[]): number {
  const sorted = [...values].sort((a, b) => a - b);
  const mid = Math.floor(sorted.length / 2);
  return sorted.length % 2 === 0
    ? (sorted[mid - 1] + sorted[mid]) / 2
    : sorted[mid];
}

const smoothedRssi = median(readings.map(r => r.rssi));
```

### 5.4.3 Outlier rejection in weighted centroid

When 4+ gateways are visible, discard the 30% with the highest estimated distance (most likely shadowed by bodies).

```typescript
function calculatePosition(readings: GatewayReading[]): Position {
  const recent = readings.filter(r => age(r.timestamp) < 3000);
  if (recent.length === 0) return { status: 'out_of_range' };
  if (recent.length === 1) return approximateFromGateway(recent[0]);

  const withDist = recent.map(r => ({
    ...r,
    dist: rssiToDistance(r.rssi, r.gateway.txPower),
  }));

  let kept = withDist;
  if (withDist.length >= 4) {
    withDist.sort((a, b) => a.dist - b.dist);
    kept = withDist.slice(0, Math.ceil(withDist.length * 0.7));
  }

  let sumWeight = 0, weightedX = 0, weightedY = 0;
  for (const r of kept) {
    const weight = 1 / (r.dist * r.dist);
    weightedX += weight * r.gateway.x;
    weightedY += weight * r.gateway.y;
    sumWeight += weight;
  }

  return {
    x: weightedX / sumWeight,
    y: weightedY / sumWeight,
    accuracy: estimateAccuracy(kept),
    status: 'active',
  };
}
```

### 5.4.4 2D Kalman Filter

Models position as a state variable with velocity. Penalizes sudden jumps between calculation cycles, smoothing trajectories when crowd temporarily confuses the centroid.

```typescript
// State: [x, y, vx, vy]
const kalman = new KalmanFilter({
  observation: { dimension: 2 },
  dynamic: { name: 'constant-speed', dimension: 4 },
});

// Each positioning cycle:
const rawPosition = calculatePosition(readings);
const smoothed = kalman.filter({
  previousCorrected: lastEstimate,
  observation: [rawPosition.x, rawPosition.y],
});
```

> **Note:** The filter introduces ~1–2 cycle latency when reacting to abrupt direction changes. Acceptable for tracking walking people.

### 5.4.5 Complementary settings

**Increased TX Power on tags:** Raising from 0 dBm to +4 dBm gives +4 dB of link margin — roughly compensating for one body in the line of sight. Cost: CR2032 battery life drops from ~6 months to ~3–4 months. Apply selectively on tags in critical zones (entrance, stage, food areas).

**Gateway installation height:** In high-traffic zones, install at **3.5–4m from the floor** instead of the 2–3m recommended in Section 3.2 for open environments. At 2.5m, the gateway sits at body height and suffers direct shadowing; at 3.5–4m, the line of sight passes above heads and recovers most of the degradation.

### 5.4.6 Expected accuracy with mitigations applied

| Condition | Without mitigation | With mitigations |
|---|---|---|
| 3+ GWs, sparse crowd (<1 person/m²) | 5–10 m | 4–8 m |
| 3+ GWs, medium crowd (2–3 people/m²) | 8–15 m | 5–10 m |
| 3+ GWs, dense crowd (4+ people/m²) | 15–25 m | 10–18 m |
| 2 GWs, medium crowd | 12–20 m | 8–15 m |
| Large hall with metal ceiling + crowd | 20–35 m | 14–22 m |

With Kalman filter added, accuracy remains stable on continuous trajectories even with momentary RSSI fluctuations.

---

## 6. Data Flow

### Real-time flow

```
1. BLE tag emits advertising every 200–500ms

2. Gateway (ESP32) scans continuously via BLE
   └─► filters by project UUID
   └─► groups readings in a 1-second window
   └─► calculates average RSSI per tag in the window

3. Gateway publishes to MQTT broker:
   topic:   location/gateway/gw-01/scan
   payload: { gateway_id, timestamp, readings: [{tag_mac, minor, rssi}] }

4. Backend (NestJS) receives via MQTT subscriber:
   └─► normalizes and validates payload
   └─► updates in-memory buffer (latest reading per gateway×tag)
   └─► triggers positioning cycle

5. Positioning Engine (every 1 second):
   └─► for each active tag, collects recent readings from all gateways
   └─► runs Weighted Centroid algorithm
   └─► persists computed position to MongoDB (positions collection)
   └─► updates the tag's currentPosition document

6. WebSocket emits to all connected clients:
   event:   positions:update
   payload: [{ tag_id, name, x, y, accuracy, status, timestamp }]

7. Frontend receives and re-renders markers on the 2D map
```

### Setup flow (pre-event)

```
1. Operator opens /gateways and registers each gateway:
   { id, name, x, y }  (coordinates on the 2D map in pixels or meters)

2. Operator opens /tags and registers each service provider:
   { mac, minor, name, role, photo? }

3. Upload the venue 2D map (PNG/SVG)

4. Calibration: operator places a tag 1m from each gateway
   and records the real TxPower (RSSI calibrated at 1m)
```

---

## 7. Data Structures

### MongoDB Collections

#### `gateways`
```json
{
  "_id": "gw-01",
  "name": "Main Entrance Gateway",
  "position": { "x": 50, "y": 20 },
  "floor": 1,
  "txPower": -59,
  "active": true,
  "lastSeen": "2026-05-19T14:32:00Z"
}
```

#### `tags`
```json
{
  "_id": "tag-001",
  "mac": "AA:BB:CC:DD:EE:01",
  "minor": 1,
  "name": "Carlos Silva",
  "role": "Sound Technician",
  "photo": "optional_url",
  "active": true,
  "currentPosition": {
    "x": 120,
    "y": 85,
    "accuracy": 6.5,
    "status": "active",
    "updatedAt": "2026-05-19T14:32:01Z"
  }
}
```

#### `positions` (history)
```json
{
  "_id": "ObjectId",
  "tagId": "tag-001",
  "x": 120,
  "y": 85,
  "accuracy": 6.5,
  "gatewaysUsed": ["gw-01", "gw-02", "gw-04"],
  "rssiReadings": [
    { "gatewayId": "gw-01", "rssi": -62 },
    { "gatewayId": "gw-02", "rssi": -71 },
    { "gatewayId": "gw-04", "rssi": -75 }
  ],
  "timestamp": "2026-05-19T14:32:01Z"
}
```

> **Required index:** `{ tagId: 1, timestamp: -1 }` for history and heatmap queries.

#### `maps`
```json
{
  "_id": "map-001",
  "name": "Floor 1 Plan",
  "imageUrl": "/maps/floor1.png",
  "widthMeters": 30,
  "heightMeters": 20,
  "widthPixels": 900,
  "heightPixels": 600
}
```

---

## 8. Environment Setup

### Prerequisites

| Tool | Version | Used by |
|---|---|---|
| Node.js | 20 LTS | Backend + Frontend |
| MongoDB | 7.x | Local server |
| Mosquitto | 2.x | Local server |
| PlatformIO | Latest | Gateway firmware |

### Repository structure

```
ble-indoor-tracking/
├── gateway/              # ESP32 firmware (C++ / PlatformIO)
│   ├── src/
│   │   ├── main.cpp      # Main loop: BLE scan + MQTT publish
│   │   ├── ble_scanner.h # Scan logic and UUID filtering
│   │   ├── mqtt_client.h # MQTT connection and publishing
│   │   └── config.h      # GATEWAY_ID, WiFi, broker, project UUID
│   └── platformio.ini
├── backend/              # NestJS API
│   ├── src/
│   │   ├── mqtt/
│   │   ├── positioning/
│   │   ├── tags/
│   │   ├── gateways/
│   │   ├── positions/
│   │   ├── websocket/
│   │   └── reports/
│   └── package.json
├── frontend/             # Next.js
│   ├── app/
│   │   ├── page.tsx      # Real-time map
│   │   ├── tags/
│   │   ├── gateways/
│   │   └── reports/
│   └── package.json
├── infra/
│   ├── mosquitto.conf
│   └── docker-compose.yml
└── docs/
    └── ble-indoor-tracking-docs.md  ← this file
```

### Local server initialization

```bash
# 1. Infrastructure
docker-compose up -d   # starts MongoDB + Mosquitto

# 2. Backend
cd backend && npm install && npm run start:dev

# 3. Frontend
cd frontend && npm install && npm run dev
```

### Gateway firmware (ESP32)

```bash
# Prerequisite: PlatformIO installed (VS Code extension or CLI)

# Edit firmware config before flashing
# gateway/src/config.h → set GATEWAY_ID, WIFI_SSID, WIFI_PASSWORD, MQTT_HOST

# Build and flash via PlatformIO CLI
cd gateway
pio run --target upload --upload-port /dev/ttyUSB0

# Serial monitor for debug
pio device monitor --baud 115200
```

---

## 9. Implementation Guide by Component

### 9.1 Gateway — BLE Scanner

**Priority:** High | **Estimated effort:** 10h

The firmware uses the `ESP32 BLE Arduino` library in continuous passive scan mode (`BLEScan`).

**Key points:**
- Use `BLEScan::setActiveScan(false)` — passive scan does not send scan requests, reducing interference and power consumption
- Filter by project UUID in the advertise callback before accumulating in the buffer
- Implement a 1s aggregation window using `millis()` to smooth RSSI
- Auto-reconnect to WiFi and MQTT broker via watchdog loop
- Settings (SSID, password, broker IP, `GATEWAY_ID`) defined in `config.h` and flashed per unit

### 9.2 Backend — MQTT Subscriber + Positioning Engine

**Priority:** High | **Estimated effort:** 18h

Two distinct components:

1. **MQTT Subscriber** — receives gateway messages and feeds an in-memory buffer (`Map<tagId → Map<gatewayId, { rssi, timestamp }>>`)

2. **Positioning Engine** — periodic job (`setInterval` 1s) that consumes the buffer, runs the algorithm, and persists results

**In-memory buffer (example):**
```typescript
// Map<tagMinor, Map<gatewayId, Reading>>
const buffer = new Map<number, Map<string, Reading>>();
```

**Key points:**
- Buffer must automatically expire readings older than 3s
- MongoDB persistence can use `updateOne` with `upsert` for the tag's `currentPosition`
- History: write only when position changes by more than N meters (avoid write flooding)

### 9.3 Frontend — Real-time 2D Map

**Priority:** High | **Estimated effort:** 16h

**Rendering approach:**

Use `react-konva` (React wrapper for Canvas API):
- Layer 1: background image (venue floor plan)
- Layer 2: fixed gateways (icons with labels)
- Layer 3: dynamic tags (circle + name, updated via WebSocket)

**Coordinate mapping:**
- Backend returns X,Y in meters
- Frontend converts to pixels using `widthPixels / widthMeters` from the registered map document

### 9.4 Reports

**Priority:** Medium | **Estimated effort:** 12h

**Heatmap:**
- MongoDB aggregation pipeline grouping positions into grid cells (e.g., 2×2m)
- Count occurrences per cell → normalize → render as a colored overlay on the map

**Time in zone:**
- Define zones as polygons on the map (registered by the operator)
- For each position in history, check which zone the X,Y falls into (point-in-polygon)
- Summarize duration per tag per zone

---

## 10. ADRs — Architecture Decision Records

### ADR-001: Tracking Technology — BLE

**Date:** 2026-05  
**Status:** Accepted

**Context:**  
We need a wireless indoor tracking technology to identify service providers in event venues. The main alternatives evaluated were BLE (Bluetooth Low Energy), LoRa, and WiFi RSSI.

**Decision:**  
Adopt **BLE with ESP32 gateways** as the tracking technology.

**Rationale:**
- BLE tags are inexpensive and available off the shelf
- High update rate (200–500ms advertising interval) — ideal for tracking people in motion
- ESP32 is versatile, programmable, and readily available
- Bluetooth is native to smartphones — a future mobile version could eliminate physical tags entirely
- Mature ecosystem: well-documented libraries and SDKs for all major platforms

**Trade-offs accepted:**
- Higher hardware cost per gateway coverage area compared to LoRa
- Greater susceptibility to 2.4GHz WiFi interference (same frequency band)
- Shorter range per gateway (~10–15m indoor vs. 50–200m for LoRa)
- Higher tag power consumption compared to LoRa

**Alternatives rejected:**
- *LoRa:* Better range and lower cost, but 1–5s update rate and fewer ready-made tag options
- *WiFi RSSI:* Existing infrastructure in most venues, but lower accuracy and more expensive tags

---

### ADR-002: Gateway→Backend Protocol — MQTT

**Date:** 2026-05  
**Status:** Accepted

**Context:**  
Gateways need to send RSSI readings to the backend with low latency and tolerance for reconnections.

**Decision:**  
Adopt **MQTT with a local Mosquitto broker**.

**Rationale:**
- Lightweight pub/sub protocol — ideal for IoT with multiple publishers (gateways)
- Fully decouples gateways from the backend (gateways don't need to know the backend's IP)
- Configurable QoS: QoS 1 (at-least-once) guarantees delivery even with brief network instability
- Mosquitto is simple to configure and runs comfortably on the same server as the backend
- Adding more gateways in the future requires no backend changes

**Trade-offs accepted:**
- Additional infrastructure dependency (broker)
- No TLS/authentication in prototype (acceptable for a controlled local network)

**Alternatives rejected:**
- *HTTP REST:* Simpler, but gateways need to know the endpoint address and there is no native pub/sub
- *Direct WebSocket:* Viable, but MQTT is more standardized for IoT patterns

---

### ADR-003: Database — MongoDB

**Date:** 2026-05  
**Status:** Accepted

**Context:**  
We need to persist real-time positions (high write rate), tag/gateway configuration, and historical data for reporting.

**Decision:**  
Adopt **MongoDB** as the single database.

**Rationale:**
- Flexible schema: the structure of `readings` and `position` varies with the number of available gateways
- High performance for point writes (upsert of current tag position)
- Native Aggregation Pipeline — well suited for heatmap and time-in-zone queries (group, project, bucket)
- Time Series Collections available for position history (automatic TTL, compression)

**Trade-offs accepted:**
- No native JOIN — cross-collection relationships resolved via `$lookup` in aggregation pipelines
- Higher overhead than a dedicated time-series database (e.g., InfluxDB) for the history collection

---

### ADR-004: Positioning Algorithm — Weighted Centroid

**Date:** 2026-05  
**Status:** Accepted

**Context:**  
The positioning algorithm needs to be robust enough for indoor tracking, implementable in a short time, and understandable to contributors and users of the project.

**Decision:**  
Adopt **RSSI-based Weighted Centroid** as the primary positioning algorithm.

**Rationale:**
- Simple to implement (~50 lines of code)
- Requires no clock synchronization between gateways (unlike TDoA)
- Works well with 3+ well-distributed gateways
- Result is visually intuitive and easy to reason about
- Accuracy of 3–15m indoors — sufficient for tracking people in circulation

**Trade-offs accepted:**
- Lower accuracy than trilateration with calibrated path-loss models
- Significant degradation with fewer than 3 gateways
- Sensitive to RSSI instability (mitigated by sliding window smoothing)

**Future roadmap:**
- Trilateration with environment-calibrated propagation model
- Kalman filter for trajectory smoothing
- RSSI fingerprinting (machine learning with a per-point RSSI map)

---

### ADR-005: Gateway Hardware — ESP32

**Date:** 2026-05  
**Status:** Accepted

**Context:**  
The gateway has a single, well-scoped responsibility: passively scan BLE beacons and publish the collected data via MQTT over WiFi. The hardware needs to be affordable, widely available, and have integrated BLE + WiFi.

**Decision:**  
Adopt **ESP32-WROOM-32** (or equivalent ESP32-DevKitC) as the gateway hardware.

**Rationale:**
- BLE 4.2/5.0 and 2.4GHz WiFi built into the same chip — no additional hardware needed
- Low cost and widely available
- C++ firmware with Arduino framework via PlatformIO — mature, well-documented ecosystem
- Low power consumption — viable with simple USB power or a power bank
- Hardware is sized exactly for the component's responsibility: no OS, filesystem, or processing beyond BLE scan and MQTT publish
- Easy to replicate: multiple units share the same firmware, differentiated only by `GATEWAY_ID` in `config.h`

**Trade-offs accepted:**
- No local filesystem or logging — debug exclusively via serial during development
- No remote firmware update out of the box (OTA possible with `ArduinoOTA`, not prioritized in this version)
- Configuration changes (SSID, broker) require reflashing (acceptable for prototype)

**Alternatives rejected:**
- *Raspberry Pi 4:* Overpowered for this role — adds significant cost, OS complexity, and Python setup for a task that fits in 200 lines of C++
- *Dedicated BLE gateway modules (e.g., Minew G1):* ~$60 USD, closed firmware, no flexibility to customize scan logic or filtering
- *ESP8266:* No native BLE — would require an external dongle, increasing cost and complexity

### ADR-006: Crowd Shadowing Mitigation

**Date:** 2026-05  
**Status:** Accepted

**Context:**  
The Weighted Centroid algorithm (ADR-004) assumes stable, symmetric RSSI across gateways. In high-traffic environments (events, trade shows, arenas at peak hours), the human body introduces additional attenuation of 3–6 dB per body in the line of sight. This attenuation is asymmetric (affects some gateways and not others depending on crowd position) and transient (changes in seconds as people move), degrading positioning accuracy significantly. A crowd of 2–3 people/m² generates position errors 1.8–2.5× larger than in a static environment.

**Decision:**  
Apply layered mitigations, in order of implementation priority:
1. **Elevated gateway installation** — 3.5–4m in high-traffic zones
2. **Median** instead of mean in the RSSI smoothing window
3. **Outlier rejection** — discard the farthest 30% of readings when 4+ gateways are visible
4. **2D Kalman filter** — smooth trajectories (recommended for production)

**Rationale:**
- Mitigations 1, 2, and 3 have very low implementation cost and recover ~50–60% of crowd-induced degradation
- Kalman filter is a natural evolution already listed in ADR-004 as roadmap, and gains priority when the operational scenario regularly includes crowds
- The Weighted Centroid remains the base algorithm — the mitigations are transparent additions, not a replacement

**Trade-offs accepted:**
- Kalman filter introduces ~1–2 cycle latency when reacting to abrupt trajectory changes
- Outlier rejection requires at least 4 visible gateways — falls back to base algorithm in edge zones with 2–3 gateways
- Median adds a small computational overhead vs. mean (negligible for windows of 3–5 samples)
- Elevated gateway installation makes maintenance harder and may complicate mounting in venues without adequate structure

**Alternatives rejected:**
- *RSSI Fingerprinting:* Theoretically more robust against crowd effects, but requires an offline calibration phase with the typical crowd already present — retained in roadmap (ADR-004)
- *Adding more gateways in high-density zones:* Structurally effective, but adds hardware cost — recommended for a production deployment
- *Increasing TX Power across all tags:* Partially compensates shadowing (+4 dB), but reduces battery life from ~6 to ~3–4 months — applicable selectively, not as a primary mitigation

**Validation metrics:**
- Mean positioning error (meters) per zone, comparing empty vs. occupied scenarios
- Position variance with a static tag under different crowd densities
- Convergence latency after tag movement (with and without Kalman filter)

---

## 11. Assumptions and Limitations

- The system operates on an **isolated local network** — no internet access required during the event
- The backend server runs on a **local machine** — no cloud infrastructure needed
- Positioning accuracy is estimated at **3–15 meters** depending on the number of gateways with line of sight to the tag
- Position update frequency is **~1 second** (limited by the backend calculation cycle)
- In environments with many walls, metal structures, or 2.4GHz WiFi equipment, RSSI can be unstable — adjust the path loss exponent `n` via on-site calibration
- The positioning algorithm does not handle **multiple floors** — single map per run in the current implementation
- Tags must have a charged battery and active advertising — no low-battery alert mechanism in this version
- Position history uses a **7-day TTL** in the prototype — configurable for production use

---

*BLE Indoor Tracking — Technical Documentation v1.0*  
*Last updated: May 2026*
