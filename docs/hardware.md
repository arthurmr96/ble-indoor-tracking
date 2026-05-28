# Hardware

## BLE Tags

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

---

## BLE Gateways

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
- Recommended height: 2–3m from the floor (above line of sight) for open areas; 3.5–4m in high-traffic zones (see [ADR-006](adr/ADR-006-crowd-shadowing.md))
- Coverage per gateway: ~15–20m radius in open space, ~8–12m with walls

See [ADR-005](adr/ADR-005-esp32-gateway.md) for the rationale behind choosing ESP32 over Raspberry Pi and other alternatives.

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

---

## Network Infrastructure

| Item | Specification | Qty |
|---|---|---|
| WiFi router | Dual-band, minimum 802.11n | 1 |
| Server (notebook/mini PC) | 8GB RAM, SSD | 1 |

**Dedicated local network:**
- Exclusive SSID for the venue (no external devices)
- Static IP per gateway (e.g., `192.168.1.10x`)
- Fixed IP for the backend server (e.g., `192.168.1.200`)
- MQTT port: 1883 (no TLS for prototype)
