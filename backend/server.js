const express = require("express");
const cors = require("cors");
const os = require("os");

const app = express();

const PORT = 3000;

// =====================================================
// Gateway positions (metres, relative to your floor plan origin).
// Set these to the actual physical (x, y) coordinates of each
// ESP32 gateway in your space before running trilateration.
//
// Example: if your room is 10 m × 8 m and you place:
//   gateway-01 at the bottom-left corner  → { x: 0, y: 0 }
//   gateway-02 at the bottom-right corner → { x: 10, y: 0 }
//   gateway-03 at the top-centre          → { x: 5,  y: 8 }
// =====================================================
const GATEWAY_POSITIONS = {
  "esp32-gateway-01": { x: 0, y: 0 },
  "esp32-gateway-02": { x: 5, y: 0 },
  // "esp32-gateway-03": { x: 2.5, y: 5 },
};

// How many seconds back to look when picking the latest reading
// from each gateway for a given tag.
const READING_WINDOW_SECONDS = 30;

// Store received readings in memory.
// This is only for prototyping.
// In production, use a database.
const readings = [];

app.use(cors());
app.use(express.json());

// Basic health-check endpoint.
app.get("/", (req, res) => {
  res.json({
    status: "running",
    service: "BLE Local Backend",
    endpoints: {
      receiveBleData: "POST /ble",
      listReadings: "GET /readings",
      latestReading: "GET /readings/latest",
      location: "GET /location/:tagMac",
    },
  });
});

// Endpoint used by the ESP32 gateway.
app.post("/ble", (req, res) => {
  const data = req.body;

  const reading = {
    gatewayId: data.gatewayId || null,
    tagMac: data.tagMac || null,
    tagName: data.tagName || null,
    rssi: typeof data.rssi === "number" ? data.rssi : null,
    distanceMeters: typeof data.distanceMeters === "number" ? data.distanceMeters : null,
    manufacturerData: data.manufacturerData || null,
    serviceData: data.serviceData || null,
    espTimestampMs: data.espTimestampMs || null,
    receivedAt: new Date().toISOString(),
  };

  readings.push(reading);

  console.log("New BLE reading received:");
  console.log(reading);

  res.status(200).json({
    success: true,
    message: "BLE data received",
    data: reading,
  });
});

// Return all received readings.
app.get("/readings", (req, res) => {
  res.json({
    total: readings.length,
    readings,
  });
});

// Return the latest received reading.
app.get("/readings/latest", (req, res) => {
  const latestReading = readings[readings.length - 1] || null;

  res.json({
    data: latestReading,
  });
});

// =====================================================
// Trilateration helpers
// =====================================================

/**
 * Given readings from 2 or more gateways (each with a known position and
 * measured distance), estimate the tag's (x, y) position.
 *
 * With 2 gateways the two circles intersect at two points; we return both
 * candidates and a midpoint. With 3+ gateways we use weighted least squares
 * to converge on a single best estimate.
 *
 * @param {Array<{x: number, y: number, d: number}>} anchors
 * @returns {{ x: number, y: number, candidates?: Array<{x, y}>, method: string }}
 */
function trilaterate(anchors) {
  if (anchors.length < 2) {
    throw new Error("Need at least 2 gateways to estimate position.");
  }

  if (anchors.length === 2) {
    return twoCircleIntersect(anchors[0], anchors[1]);
  }

  // 3+ anchors: weighted least squares (weights = 1/d² to trust closer readings more)
  return weightedLeastSquares(anchors);
}

/**
 * Two-circle intersection.
 * Returns up to 2 candidate points and a midpoint as best single estimate.
 */
function twoCircleIntersect(a1, a2) {
  const dx = a2.x - a1.x;
  const dy = a2.y - a1.y;
  const D = Math.sqrt(dx * dx + dy * dy); // distance between gateways

  if (D === 0) {
    throw new Error("Both gateways are at the same position.");
  }

  // Distance from a1 along the a1→a2 axis to the radical line
  const rA = ((a1.d * a1.d) - (a2.d * a2.d) + (D * D)) / (2 * D);

  // Half-chord length (perpendicular to a1→a2 axis)
  const h2 = (a1.d * a1.d) - (rA * rA);

  // Midpoint on the radical line (best single estimate when circles don't cross)
  const midX = a1.x + (rA * dx) / D;
  const midY = a1.y + (rA * dy) / D;

  if (h2 <= 0) {
    // Circles don't intersect — return the closest point on the radical line
    return { x: midX, y: midY, method: "2-gateway-no-intersection" };
  }

  const h = Math.sqrt(h2);

  const p1 = {
    x: midX + (h * dy) / D,
    y: midY - (h * dx) / D,
  };
  const p2 = {
    x: midX - (h * dy) / D,
    y: midY + (h * dx) / D,
  };

  return {
    x: midX,
    y: midY,
    candidates: [p1, p2],
    method: "2-gateway-two-candidates",
    note: "Two candidate positions returned. Add a 3rd gateway to resolve ambiguity.",
  };
}

/**
 * Weighted least squares trilateration for 3+ anchors.
 * Linearises by subtracting the last equation from every other, then solves.
 */
function weightedLeastSquares(anchors) {
  const n = anchors.length;
  const ref = anchors[n - 1]; // use the last anchor as the reference

  // Build the A matrix and b vector
  const A = [];
  const b = [];
  const weights = [];

  for (let i = 0; i < n - 1; i++) {
    const ai = anchors[i];
    A.push([
      2 * (ai.x - ref.x),
      2 * (ai.y - ref.y),
    ]);
    b.push(
      ai.x * ai.x - ref.x * ref.x +
      ai.y * ai.y - ref.y * ref.y +
      ref.d * ref.d - ai.d * ai.d
    );
    // Weight inversely proportional to distance squared
    weights.push(1 / (ai.d * ai.d + 0.01)); // +0.01 avoids division by zero
  }

  // Weighted normal equations: (A^T W A) x = A^T W b
  let a00 = 0, a01 = 0, a11 = 0, bw0 = 0, bw1 = 0;
  for (let i = 0; i < A.length; i++) {
    const w = weights[i];
    a00 += w * A[i][0] * A[i][0];
    a01 += w * A[i][0] * A[i][1];
    a11 += w * A[i][1] * A[i][1];
    bw0 += w * A[i][0] * b[i];
    bw1 += w * A[i][1] * b[i];
  }

  const det = a00 * a11 - a01 * a01;
  if (Math.abs(det) < 1e-10) {
    throw new Error("Gateways are collinear — cannot solve for position.");
  }

  const x = (a11 * bw0 - a01 * bw1) / det;
  const y = (a00 * bw1 - a01 * bw0) / det;

  return { x, y, method: `${n}-gateway-least-squares` };
}

// =====================================================
// Location endpoint
// GET /location/:tagMac
//
// Returns the estimated position of a BLE tag by combining
// the most recent reading from each gateway within the last
// READING_WINDOW_SECONDS seconds.
// =====================================================
app.get("/location/:tagMac", (req, res) => {
  const tagMac = req.params.tagMac.toLowerCase();
  const cutoff = new Date(Date.now() - READING_WINDOW_SECONDS * 1000).toISOString();

  // Find the most recent reading per gateway for this tag
  const latestByGateway = {};

  for (const r of readings) {
    if (!r.tagMac || r.tagMac.toLowerCase() !== tagMac) continue;
    if (r.receivedAt < cutoff) continue;
    if (r.distanceMeters === null) continue;

    const gw = r.gatewayId;
    if (!latestByGateway[gw] || r.receivedAt > latestByGateway[gw].receivedAt) {
      latestByGateway[gw] = r;
    }
  }

  const usableGateways = Object.entries(latestByGateway)
    .filter(([gwId]) => GATEWAY_POSITIONS[gwId])
    .map(([gwId, r]) => ({
      gatewayId: gwId,
      position: GATEWAY_POSITIONS[gwId],
      distanceMeters: r.distanceMeters,
      rssi: r.rssi,
      readingAge: Math.round((Date.now() - new Date(r.receivedAt).getTime()) / 1000),
    }));

  if (usableGateways.length === 0) {
    return res.status(404).json({
      success: false,
      message: `No recent readings found for tag ${tagMac} from any configured gateway.`,
    });
  }

  if (usableGateways.length === 1) {
    const gw = usableGateways[0];
    return res.json({
      success: true,
      tagMac,
      method: "1-gateway-circle-only",
      note: "Only one gateway has a recent reading. Distance estimate only — position cannot be determined.",
      gatewayPosition: gw.position,
      distanceMeters: gw.distanceMeters,
      gatewaysUsed: usableGateways,
    });
  }

  const anchors = usableGateways.map((gw) => ({
    x: gw.position.x,
    y: gw.position.y,
    d: gw.distanceMeters,
  }));

  try {
    const result = trilaterate(anchors);
    return res.json({
      success: true,
      tagMac,
      estimatedPosition: { x: parseFloat(result.x.toFixed(2)), y: parseFloat(result.y.toFixed(2)) },
      candidates: result.candidates
        ? result.candidates.map((p) => ({ x: parseFloat(p.x.toFixed(2)), y: parseFloat(p.y.toFixed(2)) }))
        : undefined,
      method: result.method,
      note: result.note,
      gatewaysUsed: usableGateways,
    });
  } catch (err) {
    return res.status(422).json({
      success: false,
      message: err.message,
      gatewaysUsed: usableGateways,
    });
  }
});

// Start backend server.
app.listen(PORT, "0.0.0.0", () => {
  console.log(`BLE backend running on port ${PORT}`);
  console.log("Use one of these URLs in your ESP32 BACKEND_URL:");

  const interfaces = os.networkInterfaces();

  Object.keys(interfaces).forEach((interfaceName) => {
    interfaces[interfaceName].forEach((networkInterface) => {
      const isIPv4 = networkInterface.family === "IPv4";
      const isExternal = !networkInterface.internal;

      if (isIPv4 && isExternal) {
        console.log(`http://${networkInterface.address}:${PORT}/ble`);
      }
    });
  });
});
