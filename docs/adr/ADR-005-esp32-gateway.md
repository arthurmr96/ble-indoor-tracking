# ADR-005: Gateway Hardware — ESP32

**Date:** 2026-05  
**Status:** Accepted

## Context

The gateway has a single, well-scoped responsibility: passively scan BLE beacons and publish the collected data via MQTT over WiFi. The hardware needs to be affordable, widely available, and have integrated BLE + WiFi.

## Decision

Adopt **ESP32-WROOM-32** (or equivalent ESP32-DevKitC) as the gateway hardware.

## Rationale

- BLE 4.2/5.0 and 2.4GHz WiFi built into the same chip — no additional hardware needed
- Low cost and widely available
- C++ firmware with Arduino framework via PlatformIO — mature, well-documented ecosystem
- Low power consumption — viable with simple USB power or a power bank
- Hardware is sized exactly for the component's responsibility: no OS, filesystem, or processing beyond BLE scan and MQTT publish
- Easy to replicate: multiple units share the same firmware, differentiated only by `GATEWAY_ID` in `config.h`

## Trade-offs accepted

- No local filesystem or logging — debug exclusively via serial during development
- No remote firmware update out of the box (OTA possible with `ArduinoOTA`, not prioritized in this version)
- Configuration changes (SSID, broker) require reflashing (acceptable for prototype)

## Alternatives rejected

- **Raspberry Pi 4:** Overpowered for this role — adds significant cost, OS complexity, and Python setup for a task that fits in 200 lines of C++
- **Dedicated BLE gateway modules (e.g., Minew G1):** ~$60 USD, closed firmware, no flexibility to customize scan logic or filtering
- **ESP8266:** No native BLE — would require an external dongle, increasing cost and complexity
