/*
  =====================================================================================
   config.h -- pin map, network identity, timing and storage file names
  =====================================================================================
  Every "magic number" the rest of the firmware needs lives here, in one place, so the
  wiring and behavior can be tuned without hunting through every file.
  =====================================================================================
*/
#pragma once               // ensures this header is only included once per translation unit
#include <Arduino.h>        // core Arduino types/functions (String, millis(), etc.)
#include <IPAddress.h>      // the IPAddress type used below for the AP's IP/gateway/subnet

// ===================== Wi-Fi Access Point =====================
// The ESP32 hosts its OWN network -- phones/laptops connect to it directly, no router
// or internet needed. The dashboard is then opened at http://192.168.4.1
#define AP_SSID       "Smart Attendance"   // the Wi-Fi network name everyone connects to
#define AP_PASSWORD   "Smart123"           // Wi-Fi password (must be 8+ characters for WPA2)
// 192.168.4.1 is the ESP32 Access Point's own default gateway address -- this is what
// WiFi.softAPConfig() below tells it to use for itself, and what the browser is pointed at.
static const IPAddress AP_IP(192, 168, 4, 1);       // the ESP32's own address on its Wi-Fi
static const IPAddress AP_GATEWAY(192, 168, 4, 1);  // same as AP_IP -- the ESP32 IS the gateway
static const IPAddress AP_SUBNET(255, 255, 255, 0); // a normal /24 subnet (up to ~250 devices)
#define WEB_PORT      80   // standard HTTP port, so "http://192.168.4.1" works with no ":80"

// ===================== Pin map =====================
// RFID reader: MFRC522, over the ESP32's default hardware SPI bus (VSPI).
//   SCK  -> GPIO18   (fixed, hardware SPI)
//   MISO -> GPIO19   (fixed, hardware SPI)
//   MOSI -> GPIO23   (fixed, hardware SPI)
//   SDA/SS (chip select) and RST are plain digital pins, chosen below.
#define PIN_RFID_SS    5    // chip-select pin to the MFRC522 (its "SDA" pin, in that module's own labeling)
#define PIN_RFID_RST   22   // reset pin to the MFRC522

// Result LEDs
#define PIN_LED_GREEN  25   // "accepted" -- recognized card, checked in/out successfully
#define PIN_LED_RED    26   // "rejected" -- unknown card, or a blocked student

// If your LEDs light up backwards (off when they should be on), flip this.
#define LED_ACTIVE_HIGH  true

// ===================== Timing =====================
#define LED_FLASH_MS              1500UL   // how long the green/red LED stays lit per scan
#define SCAN_DEBOUNCE_MS          2500UL    // ignore the *same* card being re-read this soon after its last read
#define ADD_CARD_WAIT_TIMEOUT_MS  30000UL   // "waiting for card" (Settings -> Add Student) gives up after this long
#define STATS_REFRESH_INTERVAL_MS 8000UL    // how often the dashboard's aggregate stats are recomputed from the log file
#define PRUNE_CHECK_INTERVAL_MS   (6UL*60UL*60UL*1000UL)  // how often we check whether old log lines need trimming

// ===================== Data retention =====================
// Scan history older than this is deleted automatically by logs.h's pruneOldLogsIfDue()
// (but only once the clock has synced -- see clock.h -- so it never guesses wrong).
#define LOG_RETENTION_DAYS   30

// ===================== Persisted storage (LittleFS) =====================
// LittleFS is a tiny filesystem built into the ESP32's flash chip -- these are just the
// file paths/names used on it, exactly like file paths on a PC's hard disk.
#define STUDENTS_FILE   "/students.json"   // the whole student roster, one JSON object
#define LOGS_FILE       "/logs.csv"        // every scan ever recorded, one CSV line each
#define LOGS_TMP_FILE   "/logs.tmp"        // scratch file used only while trimming old logs

// Scan outcomes, used both in logs.csv and the JSON API -- defined once here so the
// firmware (attendance.h/logs.h) and the dashboard's JavaScript always agree on the
// exact spelling of these strings.
#define RESULT_ACCEPTED          "accepted"          // known card, not blocked -> let them through
#define RESULT_REJECTED_UNKNOWN  "rejected_unknown"  // card UID not found in the roster at all
#define RESULT_REJECTED_BLOCKED  "rejected_blocked"  // known card, but currently under a block

// What an *accepted* scan actually did -- toggles every time the same student scans.
#define ACTION_CHECKIN   "checkin"    // student was absent, now marked present
#define ACTION_CHECKOUT  "checkout"   // student was present, now marked absent
#define ACTION_NONE      ""           // no action: used for every rejected scan
