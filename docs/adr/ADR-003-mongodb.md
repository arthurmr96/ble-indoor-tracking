# ADR-003: Database — MongoDB

**Date:** 2026-05  
**Status:** Accepted

## Context

We need to persist real-time positions (high write rate), tag/gateway configuration, and historical data for reporting.

## Decision

Adopt **MongoDB** as the single database.

## Rationale

- Flexible schema: the structure of `readings` and `position` varies with the number of available gateways
- High performance for point writes (upsert of current tag position)
- Native Aggregation Pipeline — well suited for heatmap and time-in-zone queries (group, project, bucket)
- Time Series Collections available for position history (automatic TTL, compression)

## Trade-offs accepted

- No native JOIN — cross-collection relationships resolved via `$lookup` in aggregation pipelines
- Higher overhead than a dedicated time-series database (e.g., InfluxDB) for the history collection

## Alternatives considered

- **InfluxDB:** Better optimized for time-series writes, but adds a second database technology and lacks the flexibility needed for tag/gateway configuration storage
- **PostgreSQL:** Strong relational model with JSONB support, but the schema flexibility and aggregation pipeline of MongoDB are more natural for this data shape
