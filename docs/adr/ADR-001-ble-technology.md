# ADR-001: Tracking Technology — BLE

**Date:** 2026-05  
**Status:** Accepted

## Context

We need a wireless indoor tracking technology to identify service providers in event venues. The main alternatives evaluated were BLE (Bluetooth Low Energy), LoRa, and WiFi RSSI.

## Decision

Adopt **BLE with ESP32 gateways** as the tracking technology.

## Rationale

- BLE tags are inexpensive and available off the shelf
- High update rate (200–500ms advertising interval) — ideal for tracking people in motion
- ESP32 is versatile, programmable, and readily available
- Bluetooth is native to smartphones — a future mobile version could eliminate physical tags entirely
- Mature ecosystem: well-documented libraries and SDKs for all major platforms

## Trade-offs accepted

- Higher hardware cost per gateway coverage area compared to LoRa
- Greater susceptibility to 2.4GHz WiFi interference (same frequency band)
- Shorter range per gateway (~10–15m indoor vs. 50–200m for LoRa)
- Higher tag power consumption compared to LoRa

## Alternatives rejected

- **LoRa:** Better range and lower cost, but 1–5s update rate and fewer ready-made tag options
- **WiFi RSSI:** Existing infrastructure in most venues, but lower accuracy and more expensive tags
