# Positioning Algorithm

## RSSI → Estimated Distance

RSSI (Received Signal Strength Indicator) decays with distance according to the log-distance path loss model:

```
d = 10 ^ ((TxPower - RSSI) / (10 * n))
```

Where:
- `TxPower` = RSSI calibrated at 1 meter distance (value from the tag, e.g., -59 dBm)
- `RSSI` = current reading in dBm
- `n` = path loss exponent (2.0 open air; 2.5–3.5 indoor with obstacles)
- `d` = estimated distance in meters

> **Note:** Indoors, RSSI is noisy. Use a sliding window of the last N samples (window of 3–5 readings) before converting to distance. Use **median** rather than mean — transient body shadowing causes outlier drops that median discards but mean does not (see [Crowd Shadowing section](#crowd-shadowing-mitigation) and [ADR-006](adr/ADR-006-crowd-shadowing.md)).

---

## Weighted Centroid (main algorithm)

With estimated distances from each gateway that sees the tag, position is computed as a weighted average by the inverse of distance squared:

```
weight_i = 1 / d_i²

X = Σ(weight_i × X_gateway_i) / Σ(weight_i)
Y = Σ(weight_i × Y_gateway_i) / Σ(weight_i)
```

**Rules:**
- Use only gateways that read the tag within the last **3 seconds**
- Minimum **2 gateways** to compute; if only 1, use approximate gateway position with an uncertainty radius
- If no gateway saw the tag in the last **10 seconds**, mark as "out of range"

**Pseudocode:**
```typescript
function calculatePosition(readings: GatewayReading[]): Position {
  const recent = readings.filter(r => age(r.timestamp) < 3000);
  if (recent.length === 0) return { status: 'out_of_range' };
  if (recent.length === 1) return approximateFromGateway(recent[0]);

  let sumWeight = 0, weightedX = 0, weightedY = 0;

  for (const r of recent) {
    const dist = rssiToDistance(r.rssi, r.gateway.txPower);
    const weight = 1 / (dist * dist);
    weightedX += weight * r.gateway.x;
    weightedY += weight * r.gateway.y;
    sumWeight += weight;
  }

  return {
    x: weightedX / sumWeight,
    y: weightedY / sumWeight,
    accuracy: estimateAccuracy(recent),
    status: 'active'
  };
}
```

See [ADR-004](adr/ADR-004-positioning-algorithm.md) for the rationale behind Weighted Centroid over trilateration and fingerprinting.

---

## Expected Accuracy

| Condition | Estimated accuracy |
|---|---|
| 3+ gateways, clear line of sight | 3–8m |
| 2 gateways, with obstacles | 8–15m |
| 1 gateway (approximate zone) | 15–25m |
| Environment with many reflective surfaces | ~30% degradation |

---

## Crowd Shadowing Mitigation

In high-traffic environments, RSSI suffers additional degradation not modeled by the standard path loss formula. The human body (60–70% water) attenuates 2.4 GHz signals by 3–6 dB per body in the line of sight. This attenuation is **asymmetric** across gateways (depends on which bodies are in each GW's line of sight) and **transient** (changes in seconds as people move).

See [ADR-006](adr/ADR-006-crowd-shadowing.md) for the full decision record.

### Physical impact

| People density | Extra attenuation | Distance error multiplier |
|---|---|---|
| Sparse (<1 person/m²) | +2–4 dB | 1.2–1.5× |
| Medium (2–3 people/m²) | +5–10 dB | 1.8–2.5× |
| Dense (4+ people/m²) | +10–15 dB | 2.5–4× |

### Mitigation 1 — Median smoothing window

Replace mean with **median** in the RSSI smoothing window. Bodies cause transient RSSI drops; median discards those outliers.

```typescript
function median(values: number[]): number {
  const sorted = [...values].sort((a, b) => a - b);
  const mid = Math.floor(sorted.length / 2);
  return sorted.length % 2 === 0
    ? (sorted[mid - 1] + sorted[mid]) / 2
    : sorted[mid];
}

const smoothedRssi = median(readings.map(r => r.rssi));
```

### Mitigation 2 — Outlier rejection in weighted centroid

When 4+ gateways are visible, discard the 30% with the highest estimated distance (most likely shadowed by bodies).

```typescript
function calculatePosition(readings: GatewayReading[]): Position {
  const recent = readings.filter(r => age(r.timestamp) < 3000);
  if (recent.length === 0) return { status: 'out_of_range' };
  if (recent.length === 1) return approximateFromGateway(recent[0]);

  const withDist = recent.map(r => ({
    ...r,
    dist: rssiToDistance(r.rssi, r.gateway.txPower),
  }));

  let kept = withDist;
  if (withDist.length >= 4) {
    withDist.sort((a, b) => a.dist - b.dist);
    kept = withDist.slice(0, Math.ceil(withDist.length * 0.7));
  }

  let sumWeight = 0, weightedX = 0, weightedY = 0;
  for (const r of kept) {
    const weight = 1 / (r.dist * r.dist);
    weightedX += weight * r.gateway.x;
    weightedY += weight * r.gateway.y;
    sumWeight += weight;
  }

  return {
    x: weightedX / sumWeight,
    y: weightedY / sumWeight,
    accuracy: estimateAccuracy(kept),
    status: 'active',
  };
}
```

### Mitigation 3 — 2D Kalman Filter

Models position as a state variable with velocity. Penalizes sudden jumps between calculation cycles, smoothing trajectories when crowd temporarily confuses the centroid.

```typescript
// State: [x, y, vx, vy]
const kalman = new KalmanFilter({
  observation: { dimension: 2 },
  dynamic: { name: 'constant-speed', dimension: 4 },
});

// Each positioning cycle:
const rawPosition = calculatePosition(readings);
const smoothed = kalman.filter({
  previousCorrected: lastEstimate,
  observation: [rawPosition.x, rawPosition.y],
});
```

> **Note:** The filter introduces ~1–2 cycle latency when reacting to abrupt direction changes. Acceptable for tracking walking people; consider tuning process noise for faster-moving objects.

### Mitigation 4 — Gateway installation height

In high-traffic zones, install gateways at **3.5–4m from the floor** instead of the standard 2–3m. At 2.5m, gateways sit at body height and suffer direct shadowing; at 3.5–4m, the line of sight passes above heads and recovers most of the degradation.

### Expected accuracy with mitigations applied

| Condition | Without mitigation | With mitigations |
|---|---|---|
| 3+ GWs, sparse crowd (<1 person/m²) | 5–10 m | 4–8 m |
| 3+ GWs, medium crowd (2–3 people/m²) | 8–15 m | 5–10 m |
| 3+ GWs, dense crowd (4+ people/m²) | 15–25 m | 10–18 m |
| 2 GWs, medium crowd | 12–20 m | 8–15 m |
| Large hall with metal ceiling + crowd | 20–35 m | 14–22 m |

With Kalman filter added, accuracy remains stable on continuous trajectories even with momentary RSSI fluctuations.
