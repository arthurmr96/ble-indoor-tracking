# ADR-004: Positioning Algorithm — Weighted Centroid

**Date:** 2026-05  
**Status:** Accepted

## Context

The positioning algorithm needs to be robust enough for indoor tracking, implementable in a short time, and understandable to contributors and users of the project.

## Decision

Adopt **RSSI-based Weighted Centroid** as the primary positioning algorithm.

## Rationale

- Simple to implement (~50 lines of code)
- Requires no clock synchronization between gateways (unlike TDoA)
- Works well with 3+ well-distributed gateways
- Result is visually intuitive and easy to reason about
- Accuracy of 3–15m indoors — sufficient for tracking people in circulation

## Trade-offs accepted

- Lower accuracy than trilateration with calibrated path-loss models
- Significant degradation with fewer than 3 gateways
- Sensitive to RSSI instability (mitigated by sliding window smoothing)

## Future roadmap

- Trilateration with environment-calibrated propagation model
- Kalman filter for trajectory smoothing (partially addressed in [ADR-006](ADR-006-crowd-shadowing.md))
- RSSI fingerprinting (machine learning with a per-point RSSI map)

## Alternatives rejected

- **Trilateration:** More accurate but requires careful per-environment path-loss calibration and is significantly harder to implement correctly
- **RSSI Fingerprinting:** Most robust against multipath and crowd effects, but requires an offline calibration phase — retained in roadmap
