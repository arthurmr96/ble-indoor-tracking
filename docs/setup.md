# Setup

## Prerequisites

| Tool | Version | Used by |
|---|---|---|
| Node.js | 20 LTS | Backend + Frontend |
| MongoDB | 7.x | Local server |
| Mosquitto | 2.x | Local server |
| PlatformIO | Latest | Gateway firmware |

## Repository Structure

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
```

---

## Server initialization

```bash
# 1. Infrastructure (MongoDB + Mosquitto via Docker)
docker-compose up -d

# 2. Backend
cd backend && npm install && npm run start:dev

# 3. Frontend
cd frontend && npm install && npm run dev
```

---

## Gateway firmware (ESP32)

**Prerequisite:** PlatformIO installed (VS Code extension or CLI)

```bash
# Edit firmware config before flashing
# gateway/src/config.h → set GATEWAY_ID, WIFI_SSID, WIFI_PASSWORD, MQTT_HOST

# Build and flash via PlatformIO CLI
cd gateway
pio run --target upload --upload-port /dev/ttyUSB0

# Serial monitor for debug
pio device monitor --baud 115200
```

Each unit gets the same firmware flashed with a different `GATEWAY_ID` in `config.h`.

---

## Network configuration

- Dedicated WiFi SSID for the venue (no external devices)
- Static IP per gateway: `192.168.1.10x`
- Static IP for backend server: `192.168.1.200`
- MQTT port: `1883` (no TLS for prototype)
