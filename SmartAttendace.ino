/*
  =====================================================================================
   SmartAttendanceSystem.ino -- main entry point
  =====================================================================================
*/
#include <WiFi.h>         // ESP32's own Wi-Fi stack, used here in Access Point mode
#include "config.h"       // every pin/constant/string shared across the project
#include "clock.h"        // browser-synced clock (nowMs(), syncTime())
#include "storage.h"      // student roster: load/save/search/block (LittleFS JSON)
#include "logs.h"         // scan history: append/query/prune (LittleFS CSV)
#include "rfid.h"         // MFRC522 reader: initRfid(), pollRfid()
#include "leds.h"         // green/red result LEDs: initLeds(), flashLed(), updateLeds()
#include "attendance.h"   // the accept/reject/toggle decision: handleCardScan()
#include "web_server.h"   // the dashboard + REST API: initWebServer(), server

// Runs once at power-on / reset. Brings every subsystem up in the order each one
// depends on the last: storage before anything that reads the roster or logs,
// hardware (LEDs/RFID) before the Wi-Fi/web server that will react to them, and
// the web server only once everything it serves data about is ready.
void setup() {
  Serial.begin(115200);   // open the USB serial link, for the boot log below
  delay(100);              // brief pause so the serial monitor has time to connect
  Serial.println(F("\n=== Smart Attendance System booting ==="));   // banner line in the serial log

  initStorage();   // mounts LittleFS and loads /students.json into the `students` vector
  initLeds();      // configures the green/red LED pins and makes sure both start off
  initRfid();      // starts SPI and brings up the MFRC522 reader chip

  backfillRecentFromFile();   // refills the "last 10 scans" RAM ring from /logs.csv's tail
  refreshStatsIfDue(true);    // force=true: compute today's/7-day stats immediately, not after a delay

  // Bring up the device's own Wi-Fi Access Point -- nothing connects to a router
  // or the internet; phones/laptops join this network directly.
  WiFi.mode(WIFI_AP);                                      // put the radio in Access-Point-only mode (no router)
  WiFi.softAPConfig(AP_IP, AP_GATEWAY, AP_SUBNET);          // fix the AP's own IP (192.168.4.1) before starting it
  WiFi.softAP(AP_SSID, AP_PASSWORD);                        // actually start broadcasting the "Smart Attendance" network
  Serial.print(F("Access Point \""));                       // start of the boot-log confirmation line
  Serial.print(AP_SSID);                                    // print the network name
  Serial.print(F("\" is up. Dashboard: http://"));          // middle of the confirmation line
  Serial.println(WiFi.softAPIP());                          // print the AP's IP (192.168.4.1) and end the line

  initWebServer();   // registers every route (web_server.h) and starts listening on port 80
  Serial.println(F("Web server ready."));        // confirms the web server is accepting connections
  Serial.print(F("Students loaded: "));          // start of a quick roster-size sanity check
  Serial.println(students.size());               // how many students were restored from flash on this boot
}

// Runs continuously once setup() finishes. Deliberately contains no delay() or
// other blocking calls anywhere in this call chain, so every one of these can
// run on every single pass without ever starving another: web requests,
// LED flash timing, the add-card timeout, log pruning/stats, and RFID polling
// all have to interleave smoothly on this one core.
void loop() {
  server.handleClient();     // processes any pending HTTP request (routes registered in web_server.h)
  updateLeds();               // turns off a flashed LED once its LED_FLASH_MS has elapsed
  updateAddCardWait();        // times out a stale "waiting for card" state in the Settings tab
  pruneOldLogsIfDue();        // periodically trims scan history older than LOG_RETENTION_DAYS
  refreshStatsIfDue(false);   // periodically recomputes the dashboard's stats cache from the log file

  String uid;                 // will receive the scanned card's UID, if any
  if (pollRfid(uid)) {        // true only on a brand-new card tap (see rfid.h)
    handleCardScan(uid);      // the full accept/reject/toggle/log/LED decision (see attendance.h)
  }
}