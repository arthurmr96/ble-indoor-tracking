# ADR-006: Crowd Shadowing Mitigation

**Date:** 2026-05  
**Status:** Accepted

## Context

The Weighted Centroid algorithm ([ADR-004](ADR-004-positioning-algorithm.md)) assumes stable, symmetric RSSI across gateways. In high-traffic environments (events, trade shows, arenas at peak hours), the human body introduces additional attenuation of 3–6 dB per body in the line of sight. This attenuation is asymmetric (affects some gateways and not others depending on crowd position) and transient (changes in seconds as people move), degrading positioning accuracy significantly. A crowd of 2–3 people/m² generates position errors 1.8–2.5× larger than in a static environment.

## Decision

Apply layered mitigations, in order of implementation priority:

1. **Elevated gateway installation** — 3.5–4m in high-traffic zones
2. **Median** instead of mean in the RSSI smoothing window
3. **Outlier rejection** — discard the farthest 30% of readings when 4+ gateways are visible
4. **2D Kalman filter** — smooth trajectories (recommended for production)

## Rationale

- Mitigations 1, 2, and 3 have very low implementation cost and recover ~50–60% of crowd-induced degradation
- Kalman filter is a natural evolution already listed in the [ADR-004](ADR-004-positioning-algorithm.md) roadmap, and gains priority when the operational scenario regularly includes crowds
- The Weighted Centroid remains the base algorithm — the mitigations are transparent additions, not a replacement

## Trade-offs accepted

- Kalman filter introduces ~1–2 cycle latency when reacting to abrupt trajectory changes
- Outlier rejection requires at least 4 visible gateways — falls back to base algorithm in edge zones with 2–3 gateways
- Median adds a small computational overhead vs. mean (negligible for windows of 3–5 samples)
- Elevated gateway installation makes maintenance harder (requires ladder/platform) and may complicate mounting in venues without adequate structure

## Alternatives rejected

- **RSSI fingerprinting:** Theoretically more robust against crowd effects, but requires an offline calibration phase with the typical crowd already present — retained in roadmap (see [ADR-004](ADR-004-positioning-algorithm.md))
- **Adding more gateways in high-density zones:** Structurally effective, but adds hardware cost — recommended for a production deployment
- **Increasing TX power across all tags:** Partially compensates shadowing (+4 dB), but reduces battery life from ~6 to ~3–4 months — applicable selectively, not as a primary mitigation

## Validation metrics

- Mean positioning error (meters) per zone, comparing empty vs. occupied scenarios
- Position variance with a static tag under different crowd densities
- Convergence latency after tag movement (with and without Kalman filter)

## Implementation details

See [positioning-algorithm.md — Crowd Shadowing Mitigation](../positioning-algorithm.md#crowd-shadowing-mitigation) for code samples.
