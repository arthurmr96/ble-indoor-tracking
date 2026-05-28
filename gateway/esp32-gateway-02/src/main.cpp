#include <WiFi.h>

#include <HTTPClient.h>
#include <esp_wifi.h>

#include <NimBLEDevice.h>

static const char* advTypeToString(uint8_t type) {
  switch (type) {
    case BLE_HCI_ADV_TYPE_ADV_IND:
      return "ADV_IND";
    case BLE_HCI_ADV_TYPE_ADV_DIRECT_IND_HD:
      return "ADV_DIRECT_IND_HD";
    case BLE_HCI_ADV_TYPE_ADV_SCAN_IND:
      return "ADV_SCAN_IND";
    case BLE_HCI_ADV_TYPE_ADV_NONCONN_IND:
      return "ADV_NONCONN_IND";
    case BLE_HCI_ADV_TYPE_ADV_DIRECT_IND_LD:
      return "ADV_DIRECT_IND_LD";
    default:
      return "UNKNOWN_ADV_TYPE";
  }
}

static const char* addressTypeToString(uint8_t type) {
  switch (type) {
    case BLE_HCI_ADV_OWN_ADDR_PUBLIC:
      return "OWN_ADDR_PUBLIC";
    case BLE_HCI_ADV_OWN_ADDR_RANDOM:
      return "OWN_ADDR_RANDOM";
    case BLE_HCI_ADV_OWN_ADDR_PRIV_PUB:
      return "OWN_ADDR_PRIV_PUB";
    case BLE_HCI_ADV_OWN_ADDR_PRIV_RAND:
      return "OWN_ADDR_PRIV_RAND";
    default:
      return "UNKNOWN_ADDR_TYPE";
  }
}

// =====================================================
// Wi-Fi configuration
// =====================================================

const char* WIFI_SSID = "Blink402";
const char* WIFI_PASSWORD = "991199101";

// Local backend endpoint.
// Replace the IP with your computer's local network IP.
// Must point at the SAME backend server as gateway-01.
// Example: http://192.168.0.120:3000/ble
const char* BACKEND_URL = "http://192.168.18.92:3000/ble";

// =====================================================
// Gateway configuration
// *** THIS IS GATEWAY 02 — keep ID unique per device ***
// Also update GATEWAY_POSITIONS in backend/server.js with
// the physical (x, y) position of this gateway in metres.
// =====================================================

const char* GATEWAY_ID = "esp32-gateway-02";

// =====================================================
// BLE configuration
// =====================================================

// Diagnostic mode for beacon bring-up (R25050325 / service data on UUID 1803).
// - Logs every device to Serial when LOG_ALL_DEVICES is true.
// - Uses active scan and longer scan window to catch sparse advertisers.
// Set DIAGNOSTIC_MODE to false for normal gateway operation.
const bool DIAGNOSTIC_MODE = true;
const bool LOG_ALL_DEVICES = true;
const bool SEND_ONLY_MATCHING = true;

// Pause Wi-Fi while scanning to reduce 2.4 GHz radio contention on ESP32.
const bool DIAGNOSTIC_PAUSE_WIFI_DURING_SCAN = DIAGNOSTIC_MODE;

// Send HTTP after scan ends (Wi-Fi back on) instead of inside BLE callbacks.
const bool DEFER_BACKEND_SEND_TO_SCAN_END = true;

const int BLE_SCAN_TIME_SECONDS = DIAGNOSTIC_MODE ? 30 : 10;
const unsigned long SCAN_INTERVAL_MS = DIAGNOSTIC_MODE ? 35000 : 10000;
const bool BLE_ACTIVE_SCAN = DIAGNOSTIC_MODE;

// Target beacon (from nRF Connect logs). Leave "" to disable each filter.
const char* TARGET_BLE_MAC = "51:00:25:05:01:45";
const char* TARGET_BLE_NAME = "R25050325";
const char* TARGET_IBEACON_UUID = "";
const char* TARGET_MANUFACTURER_DATA_PREFIX = "";

// This beacon puts identity in Service Data (UUID 1803), not Manufacturer Data.
// UUID: short form "1803" or full 128-bit both work in NimBLE logs.
const char* TARGET_SERVICE_DATA_UUID = "1803";
const char* TARGET_SERVICE_DATA_PREFIX = "510025050145";

NimBLEScan* bleScan;
int bleScanCount = 0;
int bleScanMatchedCount = 0;
int bleScanTargetBeaconCount = 0;
volatile bool bleScanInProgress = false;

unsigned long lastScanTime = 0;

struct PendingTargetReading {
  bool valid = false;
  String broadcastMac;
  String identityMac;
  String name;
  String manufacturerData;
  String serviceData;
  int rssi = -127;
};

static PendingTargetReading pendingTargetReading;

static String bytesToHexString(const std::string& data);
static void processAdvertisedDevice(const NimBLEAdvertisedDevice* advertisedDevice, bool fromScanResults);
static bool devicePassesFilters(
  const String& mac,
  const String& name,
  const String& ibeaconUUID,
  const String& manufacturerData,
  const NimBLEAdvertisedDevice* advertisedDevice
);

static String macCompactHex(const char* macWithColons) {
  String compact = macWithColons;
  compact.replace(":", "");
  compact.toUpperCase();
  return compact;
}

static String macFromCompactHex(const String& compact12) {
  if (compact12.length() < 12) {
    return "";
  }

  String mac = "";
  for (int i = 0; i < 12; i += 2) {
    if (i > 0) {
      mac += ":";
    }
    mac += compact12.substring(i, i + 2);
  }

  return mac;
}

static String extractIdentityMacFromServiceData(const NimBLEAdvertisedDevice* advertisedDevice) {
  if (!advertisedDevice->haveServiceData()) {
    return "";
  }

  String expectedCompact = macCompactHex(TARGET_BLE_MAC);
  uint8_t count = advertisedDevice->getServiceDataCount();

  for (uint8_t i = 0; i < count; i++) {
    String hex = bytesToHexString(advertisedDevice->getServiceData(i));
    int idx = hex.indexOf(expectedCompact);

    if (idx >= 0) {
      return macFromCompactHex(hex.substring(idx, idx + 12));
    }
  }

  return "";
}

static bool filterEnabled(const char* value) {
  return value != nullptr && value[0] != '\0';
}

static bool uuidMatchesTarget(const String& uuidStr, const char* targetUuid) {
  if (!filterEnabled(targetUuid)) {
    return true;
  }

  String normalized = uuidStr;
  normalized.toUpperCase();

  String target = String(targetUuid);
  target.toUpperCase();

  return normalized.indexOf(target) >= 0;
}

static String formatAllServiceData(const NimBLEAdvertisedDevice* advertisedDevice) {
  if (!advertisedDevice->haveServiceData()) {
    return "<none>";
  }

  String lines = "";
  uint8_t count = advertisedDevice->getServiceDataCount();

  for (uint8_t i = 0; i < count; i++) {
    NimBLEUUID uuid = advertisedDevice->getServiceDataUUID(i);
    std::string data = advertisedDevice->getServiceData(i);
    String hex = bytesToHexString(data);

    lines += "  UUID=";
    lines += uuid.toString().c_str();
    lines += " | Data=";
    lines += hex;
    lines += "\n";
  }

  return lines;
}

static bool serviceDataMatchesFilters(const NimBLEAdvertisedDevice* advertisedDevice) {
  if (!filterEnabled(TARGET_SERVICE_DATA_UUID) && !filterEnabled(TARGET_SERVICE_DATA_PREFIX)) {
    return true;
  }

  if (!advertisedDevice->haveServiceData()) {
    return false;
  }

  uint8_t count = advertisedDevice->getServiceDataCount();

  for (uint8_t i = 0; i < count; i++) {
    NimBLEUUID uuid = advertisedDevice->getServiceDataUUID(i);
    std::string data = advertisedDevice->getServiceData(i);
    String uuidStr = uuid.toString().c_str();
    String hex = bytesToHexString(data);

    bool prefixOk = !filterEnabled(TARGET_SERVICE_DATA_PREFIX) ||
                    hex.indexOf(String(TARGET_SERVICE_DATA_PREFIX)) >= 0;
    bool uuidOk = !filterEnabled(TARGET_SERVICE_DATA_UUID) ||
                  uuidMatchesTarget(uuidStr, TARGET_SERVICE_DATA_UUID);

    if (prefixOk && uuidOk) {
      return true;
    }

    if (prefixOk && filterEnabled(TARGET_SERVICE_DATA_PREFIX)) {
      return true;
    }
  }

  return false;
}

static bool serviceDataContainsMacIdentity(const NimBLEAdvertisedDevice* advertisedDevice) {
  if (!filterEnabled(TARGET_BLE_MAC) || !advertisedDevice->haveServiceData()) {
    return false;
  }

  return extractIdentityMacFromServiceData(advertisedDevice).length() > 0;
}

static bool isTargetBeaconCandidate(
  const String& mac,
  const String& name,
  const NimBLEAdvertisedDevice* advertisedDevice
) {
  if (filterEnabled(TARGET_BLE_MAC) && mac.equalsIgnoreCase(TARGET_BLE_MAC)) {
    return true;
  }

  if (filterEnabled(TARGET_BLE_NAME) && name.indexOf(TARGET_BLE_NAME) >= 0) {
    return true;
  }

  if (serviceDataMatchesFilters(advertisedDevice)) {
    return true;
  }

  return serviceDataContainsMacIdentity(advertisedDevice);
}

static void queueTargetReading(
  const String& broadcastMac,
  const String& identityMac,
  const String& name,
  int rssi,
  const String& manufacturerData,
  const String& serviceDataSummary
) {
  if (pendingTargetReading.valid && rssi <= pendingTargetReading.rssi) {
    return;
  }

  pendingTargetReading.valid = true;
  pendingTargetReading.broadcastMac = broadcastMac;
  pendingTargetReading.identityMac = identityMac;
  pendingTargetReading.name = name;
  pendingTargetReading.manufacturerData = manufacturerData;
  pendingTargetReading.serviceData = serviceDataSummary;
  pendingTargetReading.rssi = rssi;
}

static bool devicePassesFilters(
  const String& mac,
  const String& name,
  const String& ibeaconUUID,
  const String& manufacturerData,
  const NimBLEAdvertisedDevice* advertisedDevice
) {
  if (DIAGNOSTIC_MODE) {
    return isTargetBeaconCandidate(mac, name, advertisedDevice);
  }

  if (filterEnabled(TARGET_BLE_MAC) && !mac.equalsIgnoreCase(TARGET_BLE_MAC)) {
    return false;
  }

  if (filterEnabled(TARGET_BLE_NAME) && name.indexOf(TARGET_BLE_NAME) == -1) {
    return false;
  }

  if (filterEnabled(TARGET_IBEACON_UUID) && !ibeaconUUID.equalsIgnoreCase(TARGET_IBEACON_UUID)) {
    return false;
  }

  if (filterEnabled(TARGET_MANUFACTURER_DATA_PREFIX) &&
      !manufacturerData.startsWith(String(TARGET_MANUFACTURER_DATA_PREFIX))) {
    return false;
  }

  if (filterEnabled(TARGET_SERVICE_DATA_UUID) || filterEnabled(TARGET_SERVICE_DATA_PREFIX)) {
    if (!serviceDataMatchesFilters(advertisedDevice)) {
      return false;
    }
  }

  return true;
}

// =====================================================
// Connect ESP32 to Wi-Fi
// =====================================================

void connectToWiFi() {
  Serial.println("connectToWiFi(): start");
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("connectToWiFi(): already connected");
    return;
  }

  Serial.println();
  Serial.print("Connecting to Wi-Fi: ");
  Serial.println(WIFI_SSID);

  // Use station mode only. This avoids ESP32 creating its own access point.
  WiFi.mode(WIFI_STA);

  // Enable Wi-Fi modem sleep when both Wi-Fi and BLE are enabled.
  // This is required by the ESP32 coexistence implementation.
  WiFi.setSleep(true);

  // Disconnect from any previous connection before starting a new attempt.
  WiFi.disconnect(true);
  delay(1000);

  Serial.println("Scanning available Wi-Fi networks...");

  int networkCount = WiFi.scanNetworks();

  if (networkCount <= 0) {
    Serial.println("No Wi-Fi networks found. Make sure the router is using 2.4 GHz and the signal is strong enough.");
  } else {
    Serial.print("Networks found: ");
    Serial.println(networkCount);

    bool targetNetworkFound = false;

    for (int i = 0; i < networkCount; i++) {
      String ssid = WiFi.SSID(i);
      int32_t rssi = WiFi.RSSI(i);
      int32_t channel = WiFi.channel(i);

      Serial.print("- SSID: ");
      Serial.print(ssid);
      Serial.print(" | RSSI: ");
      Serial.print(rssi);
      Serial.print(" | Channel: ");
      Serial.println(channel);

      if (ssid == WIFI_SSID) {
        targetNetworkFound = true;
      }
    }

    if (!targetNetworkFound) {
      Serial.println("Target Wi-Fi SSID was not found in the scan result.");
      Serial.println("Check if the network name is exactly correct and if it is a 2.4 GHz network.");
    }
  }

  WiFi.scanDelete();

  Serial.println("Starting Wi-Fi connection attempt...");
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  unsigned long startAttemptTime = millis();
  const unsigned long timeoutMs = 30000;

  while (WiFi.status() != WL_CONNECTED && millis() - startAttemptTime < timeoutMs) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("Wi-Fi connected successfully.");
    Serial.print("ESP32 IP address: ");
    Serial.println(WiFi.localIP());
    Serial.print("Wi-Fi RSSI: ");
    Serial.println(WiFi.RSSI());
  } else {
    Serial.print("Failed to connect to Wi-Fi. Wi-Fi status code: ");
    Serial.println(WiFi.status());
  }
}

// =====================================================
// Convert raw BLE manufacturer data to a HEX string
// =====================================================

static String bytesToHexString(const std::string& data) {
  String hex = "";

  for (size_t i = 0; i < data.length(); i++) {
    uint8_t byteValue = static_cast<uint8_t>(data[i]);

    if (byteValue < 16) {
      hex += "0";
    }

    hex += String(byteValue, HEX);
  }

  hex.toUpperCase();

  return hex;
}

// =====================================================
// Decode iBeacon UUID (Apple format)
// =====================================================

String extractIBeaconUUID(const std::string& manufacturerData) {
  // iBeacon structure (Apple format):
  // Byte 0-1: Manufacturer ID (0x004C = Apple)
  // Byte 2-3: Type/Length (0x0215 = iBeacon)
  // Byte 4-19: UUID (16 bytes)
  // Byte 20-21: Major
  // Byte 22-23: Minor
  // Byte 24: TX Power

  if (manufacturerData.length() < 25) {
    return "NOT_IBEACON";
  }

  // Check if it's Apple manufacturer ID (0x4C00 in little-endian)
  if ((uint8_t)manufacturerData[0] != 0x4C || (uint8_t)manufacturerData[1] != 0x00) {
    return "NOT_APPLE";
  }

  // Check if it's iBeacon type (0x0215)
  if ((uint8_t)manufacturerData[2] != 0x02 || (uint8_t)manufacturerData[3] != 0x15) {
    return "NOT_IBEACON_TYPE";
  }

  // Extract UUID (16 bytes starting at offset 4)
  String uuid = "";
  for (int i = 4; i < 20; i++) {
    uint8_t byte = (uint8_t)manufacturerData[i];
    if (byte < 16) uuid += "0";
    uuid += String(byte, HEX);
  }
  uuid.toUpperCase();

  return uuid;
}

// =====================================================
// Extract iBeacon Major/Minor
// =====================================================

uint16_t extractIBeaconMajor(const std::string& manufacturerData) {
  if (manufacturerData.length() < 22) return 0;

  uint8_t high = (uint8_t)manufacturerData[20];
  uint8_t low = (uint8_t)manufacturerData[21];
  return (high << 8) | low;
}

uint16_t extractIBeaconMinor(const std::string& manufacturerData) {
  if (manufacturerData.length() < 24) return 0;

  uint8_t high = (uint8_t)manufacturerData[22];
  uint8_t low = (uint8_t)manufacturerData[23];
  return (high << 8) | low;
}

// =====================================================
// Convert RSSI to estimated distance in metres
// Formula: d = 10 ^ ((txPower - rssi) / (10 * n))
//   txPower: calibrated RSSI at 1 m (measure empirically; -65 is a safe start)
//   n: path-loss exponent (2.0 free-space, 2–4 indoors)
// =====================================================

static float rssiToMeters(int rssi, int txPower = -65, float n = 2.5f) {
  return pow(10.0f, (txPower - rssi) / (10.0f * n));
}

// =====================================================
// Send BLE reading to the local backend
// =====================================================

void sendToBackend(
  const String& tagMac,
  const String& tagName,
  int rssi,
  const String& manufacturerData,
  const String& serviceDataSummary
) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Wi-Fi disconnected. Trying to reconnect...");
    connectToWiFi();

    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("Could not reconnect to Wi-Fi. Data was not sent.");
      return;
    }
  }

  HTTPClient http;

  http.begin(BACKEND_URL);
  http.addHeader("Content-Type", "application/json");

  float distanceM = rssiToMeters(rssi);

  String payload = "{";
  payload += "\"gatewayId\":\"" + String(GATEWAY_ID) + "\",";
  payload += "\"tagMac\":\"" + tagMac + "\",";
  payload += "\"tagName\":\"" + tagName + "\",";
  payload += "\"rssi\":" + String(rssi) + ",";
  payload += "\"distanceMeters\":" + String(distanceM, 2) + ",";
  payload += "\"manufacturerData\":\"" + manufacturerData + "\",";
  payload += "\"serviceData\":\"" + serviceDataSummary + "\",";
  payload += "\"espTimestampMs\":" + String(millis());
  payload += "}";

  Serial.println("Sending payload to backend:");
  Serial.println(payload);

  int responseCode = http.POST(payload);

  if (responseCode > 0) {
    Serial.print("HTTP response code: ");
    Serial.println(responseCode);

    String responseBody = http.getString();
    Serial.println("Backend response:");
    Serial.println(responseBody);
  } else {
    Serial.print("HTTP request failed. Error code: ");
    Serial.println(responseCode);
  }

  http.end();
}

static void flushPendingTargetToBackend() {
  if (!pendingTargetReading.valid) {
    return;
  }

  String tagMac = pendingTargetReading.identityMac.length() > 0
    ? pendingTargetReading.identityMac
    : pendingTargetReading.broadcastMac;

  Serial.println("Posting best target reading from this scan...");
  Serial.print("Broadcast MAC: ");
  Serial.println(pendingTargetReading.broadcastMac);
  Serial.print("Identity MAC (from service data): ");
  Serial.println(pendingTargetReading.identityMac.length() > 0
    ? pendingTargetReading.identityMac
    : "<none>");

  sendToBackend(
    tagMac,
    pendingTargetReading.name,
    pendingTargetReading.rssi,
    pendingTargetReading.manufacturerData,
    pendingTargetReading.serviceData
  );

  bleScanMatchedCount++;
  pendingTargetReading.valid = false;
}

static void rescanStoredResultsForTarget(const NimBLEScanResults& scanResults) {
  int count = scanResults.getCount();

  for (int i = 0; i < count; i++) {
    const NimBLEAdvertisedDevice* device = scanResults.getDevice(i);
    if (device != nullptr) {
      processAdvertisedDevice(device, true);
    }
  }
}

static void pauseWiFiForBleScan() {
  if (!DIAGNOSTIC_PAUSE_WIFI_DURING_SCAN) {
    return;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("Pausing Wi-Fi during BLE scan...");
    WiFi.disconnect(false);
    delay(100);
  }
}

// =====================================================
// BLE scan callback
// This function is called every time a BLE device is found.
// =====================================================

static void processAdvertisedDevice(const NimBLEAdvertisedDevice* advertisedDevice, bool fromScanResults) {
  String mac = advertisedDevice->getAddress().toString().c_str();

  String name = "";
  if (advertisedDevice->haveName()) {
    name = advertisedDevice->getName().c_str();
  }

  int rssi = advertisedDevice->getRSSI();

  uint8_t advType = advertisedDevice->getAdvType();
  uint8_t addrType = advertisedDevice->getAddressType();

  String manufacturerData = "";
  if (advertisedDevice->haveManufacturerData()) {
    manufacturerData = bytesToHexString(advertisedDevice->getManufacturerData());
  }

  String serviceDataLog = formatAllServiceData(advertisedDevice);
  String serviceDataForPayload = serviceDataLog;
  serviceDataForPayload.replace("\"", "'");
  serviceDataForPayload.replace("\n", "\\n");

  String identityMac = extractIdentityMacFromServiceData(advertisedDevice);

  String ibeaconUUID = "";
  uint16_t ibeaconMajor = 0;
  uint16_t ibeaconMinor = 0;
  if (advertisedDevice->haveManufacturerData()) {
    ibeaconUUID = extractIBeaconUUID(advertisedDevice->getManufacturerData());
    if (!ibeaconUUID.startsWith("NOT_")) {
      ibeaconMajor = extractIBeaconMajor(advertisedDevice->getManufacturerData());
      ibeaconMinor = extractIBeaconMinor(advertisedDevice->getManufacturerData());
    }
  }

  bool matchesFilters = devicePassesFilters(
    mac,
    name,
    ibeaconUUID,
    manufacturerData,
    advertisedDevice
  );
  bool targetBeaconCandidate = isTargetBeaconCandidate(mac, name, advertisedDevice);
  bool matchesServiceData = serviceDataMatchesFilters(advertisedDevice);

  if (!fromScanResults) {
    bleScanCount++;
  }

  if (targetBeaconCandidate) {
    bool firstDetectionThisScan = !pendingTargetReading.valid;

    queueTargetReading(
      mac,
      identityMac,
      name,
      rssi,
      manufacturerData,
      serviceDataForPayload
    );

    if (firstDetectionThisScan) {
      bleScanTargetBeaconCount++;
    }
  }

  if (!LOG_ALL_DEVICES && !targetBeaconCandidate) {
    return;
  }

  if (fromScanResults) {
    return;
  }

  Serial.println("----------------------------------------");
  if (LOG_ALL_DEVICES) {
    Serial.print("BLE scan device #");
    Serial.println(bleScanCount);
    Serial.print("MAC (broadcast): ");
    Serial.println(mac);
    Serial.print("MAC (identity in service data): ");
    Serial.println(identityMac.length() > 0 ? identityMac : "<none>");
    Serial.print("Name: ");
    Serial.println(name.length() > 0 ? name : "<none>");
    Serial.print("RSSI: ");
    Serial.println(rssi);
    Serial.print("Manufacturer Data: ");
    Serial.println(manufacturerData.length() > 0 ? manufacturerData : "<none>");
    Serial.println("Service Data:");
    Serial.println(serviceDataLog);
    if (!ibeaconUUID.startsWith("NOT_")) {
      Serial.print("iBeacon UUID: ");
      Serial.println(ibeaconUUID);
      Serial.print("iBeacon Major: ");
      Serial.println(ibeaconMajor);
      Serial.print("iBeacon Minor: ");
      Serial.println(ibeaconMinor);
    }
    Serial.print("Advertisement type: ");
    Serial.print(advType);
    Serial.print(" (");
    Serial.print(advTypeToString(advType));
    Serial.println(")");
    Serial.print("Address type: ");
    Serial.print(addrType);
    Serial.print(" (");
    Serial.print(addressTypeToString(addrType));
    Serial.println(")");
    Serial.print("Target beacon candidate: ");
    Serial.println(targetBeaconCandidate ? "YES" : "NO");
    Serial.print("Match Service Data filters: ");
    Serial.println(matchesServiceData ? "YES" : "NO");
    if (targetBeaconCandidate) {
      Serial.println("*** TARGET BEACON CANDIDATE (queued) ***");
    } else if (advertisedDevice->haveServiceData()) {
      Serial.println("(has service data but is not the target beacon)");
    }
  } else {
    Serial.println("TARGET BEACON CANDIDATE");
    Serial.print("MAC: ");
    Serial.println(mac);
    if (identityMac.length() > 0) {
      Serial.print("Identity MAC: ");
      Serial.println(identityMac);
    }
    Serial.print("Name: ");
    Serial.println(name.length() > 0 ? name : "<none>");
    Serial.print("RSSI: ");
    Serial.println(rssi);
    if (manufacturerData.length() > 0) {
      Serial.print("Manufacturer Data: ");
      Serial.println(manufacturerData);
    }
    if (advertisedDevice->haveServiceData()) {
      Serial.print("Service Data: ");
      Serial.println(serviceDataLog);
    }
    Serial.println("*** TARGET BEACON CANDIDATE (queued) ***");
  }

  if (!targetBeaconCandidate) {
    return;
  }

  bool shouldSendNow = !DEFER_BACKEND_SEND_TO_SCAN_END &&
    (targetBeaconCandidate || matchesFilters || !SEND_ONLY_MATCHING);

  if (shouldSendNow) {
    bleScanMatchedCount++;
    Serial.println("Sending reading to backend...");
    String tagMac = identityMac.length() > 0 ? identityMac : mac;
    sendToBackend(tagMac, name, rssi, manufacturerData, serviceDataForPayload);
    pendingTargetReading.valid = false;
  }
}

class AdvertisedDeviceCallbacks : public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice* advertisedDevice) override {
    processAdvertisedDevice(advertisedDevice, false);
  }

  void onScanEnd(const NimBLEScanResults& scanResults, int reason) override {
    rescanStoredResultsForTarget(scanResults);

    if (DIAGNOSTIC_PAUSE_WIFI_DURING_SCAN) {
      Serial.println("Resuming Wi-Fi after BLE scan...");
      connectToWiFi();
    }

    if (DEFER_BACKEND_SEND_TO_SCAN_END && pendingTargetReading.valid) {
      flushPendingTargetToBackend();
    }

    bleScanInProgress = false;
    lastScanTime = millis();

    Serial.println("BLE scan finished (onScanEnd)");
    Serial.print("Scan reason: ");
    Serial.println(reason);
    Serial.print("Scan results count: ");
    Serial.println(scanResults.getCount());
    Serial.print("Devices found via callback: ");
    Serial.println(bleScanCount);
    Serial.print("Devices sent to backend: ");
    Serial.println(bleScanMatchedCount);
    Serial.print("Target beacon candidates this scan: ");
    Serial.println(bleScanTargetBeaconCount);

    if (bleScanTargetBeaconCount > 0 && bleScanMatchedCount == 0) {
      Serial.println("WARNING: target beacon seen but HTTP send failed (check Wi-Fi/backend URL).");
    } else if (bleScanTargetBeaconCount == 0) {
      Serial.println("Target beacon not seen this scan.");
      Serial.println("Tip: keep phone disconnected from beacon; it advertises rarely.");
    }

    Serial.println("---");
  }
};

// =====================================================
// Setup
// =====================================================

void setup() {
  Serial.begin(115200);

  delay(1000);

  Serial.println("Starting ESP32 BLE Gateway...");

  Serial.println("setup(): initializing NimBLE before Wi-Fi connect");
  Serial.println("setup(): initializing NimBLE");
  NimBLEDevice::init("esp32-ble-gateway");
  Serial.println("setup(): NimBLE initialized");

  Serial.println("setup(): getting BLE scan object");
  bleScan = NimBLEDevice::getScan();
  if (!bleScan) {
    Serial.println("ERROR: NimBLEDevice::getScan() returned null");
    while (true) {
      delay(1000);
    }
  }
  Serial.println("setup(): BLE scan object obtained");

  Serial.println("setup(): setting scan callbacks");
  bleScan->setScanCallbacks(new AdvertisedDeviceCallbacks(), true);
  Serial.println("setup(): scan callbacks set (duplicates enabled)");

  bleScan->setActiveScan(BLE_ACTIVE_SCAN);
  Serial.print("setup(): active BLE scan = ");
  Serial.println(BLE_ACTIVE_SCAN ? "ON" : "OFF");

  bleScan->setDuplicateFilter(0);
  bleScan->setScanResponseTimeout(500);

  if (DIAGNOSTIC_MODE) {
    bleScan->setInterval(100);
    bleScan->setWindow(99);
    Serial.println("setup(): diagnostic scan duty ~100% (100ms interval/window)");
  } else {
    bleScan->setInterval(480);
    bleScan->setWindow(320);
  }

  Serial.println("setup(): calling connectToWiFi()");
  connectToWiFi();
  Serial.println("setup(): connectToWiFi() completed");

  Serial.println("BLE Gateway started.");
  if (DIAGNOSTIC_MODE) {
    Serial.println("=== DIAGNOSTIC MODE ON ===");
    Serial.print("Scan duration (s): ");
    Serial.println(BLE_SCAN_TIME_SECONDS);
    Serial.print("Log all devices: ");
    Serial.println(LOG_ALL_DEVICES ? "YES" : "NO");
    Serial.print("Send only matching: ");
    Serial.println(SEND_ONLY_MATCHING ? "YES" : "NO");
  }
}

// =====================================================
// Main loop
// =====================================================

void loop() {
  if (bleScanInProgress || bleScan->isScanning()) {
    delay(50);
    return;
  }

  unsigned long currentTime = millis();

  if (currentTime - lastScanTime < SCAN_INTERVAL_MS) {
    delay(50);
    return;
  }

  bleScanCount = 0;
  bleScanMatchedCount = 0;
  bleScanTargetBeaconCount = 0;
  pendingTargetReading.valid = false;

  Serial.println();
  Serial.println("Starting BLE scan...");
  Serial.print("Target BLE MAC filter: ");
  Serial.println(filterEnabled(TARGET_BLE_MAC) ? TARGET_BLE_MAC : "<none>");
  Serial.print("Target BLE Name filter: ");
  Serial.println(filterEnabled(TARGET_BLE_NAME) ? TARGET_BLE_NAME : "<none>");
  Serial.print("Target Service Data UUID: ");
  Serial.println(filterEnabled(TARGET_SERVICE_DATA_UUID) ? TARGET_SERVICE_DATA_UUID : "<none>");
  Serial.print("Target Service Data prefix: ");
  Serial.println(filterEnabled(TARGET_SERVICE_DATA_PREFIX) ? TARGET_SERVICE_DATA_PREFIX : "<none>");

  bleScanInProgress = true;
  pauseWiFiForBleScan();

  if (!bleScan->start(BLE_SCAN_TIME_SECONDS, false)) {
    bleScanInProgress = false;
    Serial.println("ERROR: BLE scan failed to start.");
    lastScanTime = millis();
    return;
  }

  Serial.print("BLE scan running for ");
  Serial.print(BLE_SCAN_TIME_SECONDS);
  Serial.println(" s (async — wait for onScanEnd)...");

  delay(50);
}