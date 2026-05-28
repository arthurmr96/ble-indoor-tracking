# Data Structures

## MongoDB Collections

### `gateways`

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

### `tags`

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

### `positions` (history)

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

### `maps`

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
