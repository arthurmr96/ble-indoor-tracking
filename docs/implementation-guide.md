# Implementation Guide

## Gateway — BLE Scanner

**Priority:** High | **Estimated effort:** 10h

The firmware uses the `ESP32 BLE Arduino` library in continuous passive scan mode (`BLEScan`).

**Key points:**
- Use `BLEScan::setActiveScan(false)` — passive scan does not send scan requests, reducing interference and power consumption
- Filter by project UUID in the advertise callback before accumulating in the buffer
- Implement a 1s aggregation window using `millis()` to smooth RSSI
- Auto-reconnect to WiFi and MQTT broker via watchdog loop
- Settings (SSID, password, broker IP, `GATEWAY_ID`) defined in `config.h` and flashed per unit

---

## Backend — MQTT Subscriber + Positioning Engine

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

---

## Frontend — Real-time 2D Map

**Priority:** High | **Estimated effort:** 16h

**Rendering approach:**

Use `react-konva` (React wrapper for Canvas API):
- Layer 1: background image (venue floor plan)
- Layer 2: fixed gateways (icons with labels)
- Layer 3: dynamic tags (circle + name, updated via WebSocket)

**Coordinate mapping:**
- Backend returns X,Y in meters
- Frontend converts to pixels using `widthPixels / widthMeters` from the registered map document

---

## Reports

**Priority:** Medium | **Estimated effort:** 12h

**Heatmap:**
- MongoDB aggregation pipeline grouping positions into grid cells (e.g., 2×2m)
- Count occurrences per cell → normalize → render as a colored overlay on the map

**Time in zone:**
- Define zones as polygons on the map (registered by the operator)
- For each position in history, check which zone the X,Y falls into (point-in-polygon)
- Summarize duration per tag per zone
