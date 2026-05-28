# ADR-002: Gateway→Backend Protocol — MQTT

**Date:** 2026-05  
**Status:** Accepted

## Context

ESP32 gateways connect to the local WiFi network and need to send RSSI readings to the backend with low latency and tolerance for reconnections.

## Decision

Adopt **MQTT with a local Mosquitto broker**.

## Rationale

- Lightweight pub/sub protocol — ideal for IoT with multiple publishers (gateways)
- Fully decouples gateways from the backend (gateways don't need to know the backend's IP)
- Configurable QoS: QoS 1 (at-least-once) guarantees delivery even with brief network instability
- Mosquitto is simple to configure and runs comfortably on the same server as the backend
- Adding more gateways in the future requires no backend changes

## Trade-offs accepted

- Additional infrastructure dependency (broker)
- No TLS/authentication in prototype (acceptable for a controlled local network)

## Alternatives rejected

- **HTTP REST:** Simpler, but gateways need to know the endpoint address and there is no native pub/sub
- **Direct WebSocket:** Viable, but MQTT is more standardized for IoT patterns
