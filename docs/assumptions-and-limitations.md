# Assumptions and Limitations

- The system operates on an **isolated local network** — no internet access required during the event
- The backend server runs on a **local machine** — no cloud infrastructure needed
- Positioning accuracy is estimated at **3–15 meters** depending on the number of gateways with line of sight to the tag
- Position update frequency is **~1 second** (limited by the backend calculation cycle)
- In environments with many walls, metal structures, or 2.4GHz WiFi equipment, RSSI can be unstable — adjust the path loss exponent `n` via on-site calibration
- The positioning algorithm does not handle **multiple floors** — single map per run in the current implementation
- Tags must have a charged battery and active advertising — no low-battery alert mechanism in this version
- Position history uses a **7-day TTL** in the prototype — configurable for production use
