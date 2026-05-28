# Data Flow

## Real-time Flow

```
1. BLE tag emits advertising every 200–500ms

2. Gateway (ESP32) scans continuously via BLE
   └─► filters by project UUID
   └─► groups readings in a 1-second window
   └─► calculates average RSSI per tag in the window

3. Gateway publishes to MQTT broker over WiFi:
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

---

## Setup Flow (pre-event)

```
1. Operator opens /gateways and registers each gateway:
   { id, name, x, y }  (coordinates on the 2D map in pixels or meters)

2. Operator opens /tags and registers each service provider:
   { mac, minor, name, role, photo? }

3. Upload the venue 2D map (PNG/SVG)

4. Calibration: operator places a tag 1m from each gateway
   and records the real TxPower (RSSI calibrated at 1m)
```
