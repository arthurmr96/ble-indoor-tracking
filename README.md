# BLE Indoor Tracking

Real-time indoor location tracking of service providers using Bluetooth Low Energy (BLE).

> **Status:** Active Development | **Version:** 1.0

---

## Overview

This open source project implements a real-time indoor positioning system using BLE beacons and fixed gateways. Service providers carry BLE tags that broadcast continuously. Fixed BLE gateways distributed throughout the environment capture those signals and measure signal strength (RSSI). A backend engine estimates each tag's position and streams it to a 2D map visualization in real time.

### Problem it solves

In indoor venues (trade shows, arenas, hospitals, parks), operators have no real-time visibility over where each service provider is. This causes operational inefficiency, slow response times, and no post-event analytics.

---

## System Architecture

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
│  ESP32 +    ESP32 +    ESP32 +    ESP32 +    ESP32 +            │
│  BLE+WiFi   BLE+WiFi   BLE+WiFi   BLE+WiFi   BLE+WiFi          │
└───────────────────────────┬─────────────────────────────────────┘
                            │ MQTT over WiFi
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

### Component summary

| Component | Technology | Responsibility |
|---|---|---|
| BLE Tag | iBeacon (generic) | Broadcast BLE signal with unique UUID |
| BLE Gateway | ESP32 + built-in BLE + WiFi | Scan tags, publish RSSI via MQTT over WiFi |
| MQTT Broker | Mosquitto | Route messages between gateways and backend |
| Backend | NestJS (Node.js) | Process RSSI, compute position, persist data, serve WebSocket |
| Database | MongoDB | Persist tags, gateways, positions, and history |
| Frontend | Next.js + React | Display real-time 2D map, reports |

---

## Quick Start

```bash
# 1. Infrastructure
docker-compose up -d   # starts MongoDB + Mosquitto

# 2. Backend
cd backend && npm install && npm run start:dev

# 3. Frontend
cd frontend && npm install && npm run dev
```

See [docs/setup.md](docs/setup.md) for full environment setup including gateway firmware flashing.

---

## Repository Structure

```
ble-indoor-tracking/
├── gateway/              # ESP32 firmware (C++ / PlatformIO)
│   ├── src/
│   │   ├── main.cpp
│   │   ├── ble_scanner.h
│   │   ├── mqtt_client.h
│   │   └── config.h
│   └── platformio.ini
├── backend/              # NestJS API
│   └── src/
│       ├── mqtt/
│       ├── positioning/
│       ├── tags/
│       ├── gateways/
│       ├── positions/
│       ├── websocket/
│       └── reports/
├── frontend/             # Next.js
│   └── app/
│       ├── page.tsx
│       ├── tags/
│       ├── gateways/
│       └── reports/
├── infra/
│   ├── mosquitto.conf
│   └── docker-compose.yml
└── docs/
    ├── hardware.md
    ├── software-components.md
    ├── positioning-algorithm.md
    ├── data-flow.md
    ├── data-structures.md
    ├── setup.md
    ├── implementation-guide.md
    ├── assumptions-and-limitations.md
    └── adr/
        ├── ADR-001-ble-technology.md
        ├── ADR-002-mqtt-protocol.md
        ├── ADR-003-mongodb.md
        ├── ADR-004-positioning-algorithm.md
        ├── ADR-005-esp32-gateway.md
        └── ADR-006-crowd-shadowing.md
```

---

## Documentation

| Document | Description |
|---|---|
| [Hardware](docs/hardware.md) | BLE tags, ESP32 gateways, network infrastructure |
| [Software Components](docs/software-components.md) | Firmware, broker, backend modules, frontend pages |
| [Positioning Algorithm](docs/positioning-algorithm.md) | RSSI→distance model, weighted centroid, Kalman filter |
| [Data Flow](docs/data-flow.md) | Real-time and setup data flows |
| [Data Structures](docs/data-structures.md) | MongoDB collections and schemas |
| [Setup](docs/setup.md) | Environment prerequisites and initialization |
| [Implementation Guide](docs/implementation-guide.md) | Per-component implementation notes and effort estimates |
| [Assumptions & Limitations](docs/assumptions-and-limitations.md) | Known constraints and scope boundaries |

### Architecture Decision Records

| ADR | Decision |
|---|---|
| [ADR-001](docs/adr/ADR-001-ble-technology.md) | Tracking technology — BLE |
| [ADR-002](docs/adr/ADR-002-mqtt-protocol.md) | Gateway→Backend protocol — MQTT |
| [ADR-003](docs/adr/ADR-003-mongodb.md) | Database — MongoDB |
| [ADR-004](docs/adr/ADR-004-positioning-algorithm.md) | Positioning algorithm — Weighted Centroid |
| [ADR-005](docs/adr/ADR-005-esp32-gateway.md) | Gateway hardware — ESP32 |
| [ADR-006](docs/adr/ADR-006-crowd-shadowing.md) | Crowd shadowing mitigation |

---

## Contributing

Contributions are welcome. Please open an issue to discuss significant changes before submitting a pull request.

---

*BLE Indoor Tracking — v1.0 | Last updated: May 2026*
