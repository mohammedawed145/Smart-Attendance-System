/*
  =====================================================================================
   web_server.h -- the HTTP server: serves the dashboard and its JSON API
  =====================================================================================
  Routes:
    GET  /                              -> the dashboard page (web_pages.h)
    GET  /api/status                    -> ssid/ip/uptime/time-sync state
    POST /api/time                      -> { epochMs, tzOffsetMin } syncs the clock
    GET  /api/stats                     -> dashboard aggregate stats + last-7-days
    GET  /api/recent                    -> last 10 scans (ring buffer)
    GET  /api/students?query=&limit=    -> search/list students (Block + Individual tabs)
    GET  /api/student?id=N              -> one student
    DELETE /api/student?id=N            -> remove a student
    POST /api/student/block?id=N        -> { minutes, hours, days }
    POST /api/student/unblock?id=N
    POST /api/students/wait-for-card         -> start "add student" card capture
    GET  /api/students/wait-for-card/status  -> idle / waiting / captured
    POST /api/students/wait-for-card/cancel
    POST /api/students                  -> { name, phone, group } finishes the capture
    GET  /api/logs?query=&studentId=&result=&limit=&offset= -> paginated history
    POST /api/logs/clear                -> wipe all stored history
  =====================================================================================
*/
#pragma once               // include this header only once
#include <WebServer.h>      // the ESP32 HTTP server library
#include <ArduinoJson.h>    // JsonDocument, used to build/parse every request and response
#include "config.h"         // WEB_PORT, AP_SSID
#include "clock.h"          // syncTime()/isTimeSynced()/nowMs(), for /api/time and block countdowns
#include "storage.h"        // Student struct and roster functions
#include "logs.h"           // LogEntry struct and log functions
#include "attendance.h"     // startAddCardWait()/blockStudent()/etc.
#include "web_pages.h"      // INDEX_HTML, the dashboard page itself

// The ESP32 WebServer library's "WebServer" object does the actual HTTP parsing
// and socket handling; every server.on(...) call below just registers which
// function handles which path/method, and server.handleClient() (called every
// loop() iteration, in the .ino file) is what actually processes requests.
WebServer server(WEB_PORT);   // the one server instance, listening on port 80

// ----------------------------- small helpers -----------------------------
// Serializes a JsonDocument straight to the HTTP response as a 200 OK. Every
// handler below ends by building a JsonDocument and calling this (directly, or
// via sendOk()) to send it back to the browser.
static void sendJson(JsonDocument &doc) {
  String out;                                    // where the JSON text will be written
  serializeJson(doc, out);                         // turn the JsonDocument into actual JSON text
  server.send(200, "application/json", out);      // send it back as a 200 OK response
}

// Shorthand for the common "{ ok: true/false, message: '...' }" shaped response
// used by every action endpoint (block/unblock/delete/clear/etc.) to report
// success or failure, optionally with a human-readable reason.
static void sendOk(bool ok, const char *message = nullptr) {
  JsonDocument doc;                             // a fresh, empty JSON object to build
  doc["ok"] = ok;                                 // whether the action succeeded
  if (message) doc["message"] = message;         // an optional human-readable reason, if given
  sendJson(doc);                                  // send it as the response
}

// Serializes one Student into a JSON object -- shared by every endpoint that
// returns student data, so the JSON shape (and the blocked/remainingMs
// computation) stays identical whether it's one student or a whole list of them.
static void writeStudentJson(JsonObject o, const Student &s) {
  o["id"]      = s.id;             // copy each field of the struct into the JSON object
  o["uid"]     = s.uid;
  o["name"]    = s.name;
  o["phone"]   = s.phone;
  o["group"]   = s.group;
  o["present"] = s.present;
  o["lastScanAt"] = s.lastScanAt;
  bool blocked = isStudentBlocked(s);   // re-checks expiry live, not just the stored flag
  o["blocked"] = blocked;                 // the live blocked/not-blocked state
  o["blockedAt"] = s.blockedAt;           // raw timestamps, in case the browser wants them
  o["blockedUntil"] = s.blockedUntil;
  if (blocked && isTimeSynced()) {          // only computable if we're blocked AND know the real time
    // How much time is left on the block, in ms -- lets the Block tab show a
    // live countdown without the browser needing to do its own date math.
    double remaining = s.blockedUntil - nowMs();     // time left, which could be slightly negative right at expiry
    o["remainingMs"] = remaining > 0 ? remaining : 0;   // never report a negative remaining time
  } else {
    o["remainingMs"] = nullptr;    // not blocked, or clock unknown -- no countdown to show
  }
}

// Serializes one LogEntry into a JSON object -- shared by /api/recent and
// /api/logs so both return scans in exactly the same shape.
static void writeLogJson(JsonObject o, const LogEntry &e) {
  o["epochMs"]   = e.epochMs;      // copy each field of the log entry into the JSON object
  o["uid"]       = e.uid;
  o["studentId"] = e.studentId;
  o["name"]      = e.name;
  o["group"]     = e.group;
  o["action"]    = e.action;
  o["result"]    = e.result;
}

// ----------------------------- route handlers -----------------------------
// GET / -- serves the entire dashboard (HTML+CSS+JS) straight out of flash.
// send_P (the "_P" = PROGMEM variant of send) streams INDEX_HTML directly from
// program memory rather than copying it into RAM first, important since the
// whole page is a sizeable embedded string (see web_pages.h).
static void handleRoot() {
  server.send_P(200, "text/html", INDEX_HTML);   // stream the PROGMEM-stored page straight to the browser
}

// GET /api/status -- basic device identity info, polled occasionally by the
// dashboard's header/footer (network name, uptime, whether the clock has synced).
static void handleGetStatus() {
  JsonDocument doc;
  doc["ssid"] = AP_SSID;                 // the Wi-Fi network name, from config.h
  doc["ip"]   = "192.168.4.1";           // the dashboard's own fixed address
  doc["uptime"] = millis();              // how long the device has been running
  doc["timeSynced"] = isTimeSynced();    // whether a browser has ever synced the clock
  sendJson(doc);
}

// POST /api/time -- the browser-clock-sync endpoint (see clock.h's header
// comment for the full "why no RTC" explanation). The page's JS calls this once
// on load and periodically afterward with its own Date.now() and timezone offset.
static void handlePostTime() {
  JsonDocument body;                                                     // where the parsed request body goes
  DeserializationError err = deserializeJson(body, server.arg("plain"));   // parse the raw POST body as JSON
  if (err || body["epochMs"].isNull()) { sendOk(false, "Bad request body"); return; }   // malformed or missing field
  double epochMs = body["epochMs"].as<double>();    // the browser's current time, as epoch ms
  int tz = body["tzOffsetMin"] | 0;                   // the browser's timezone offset, default 0 if missing
  syncTime(epochMs, tz);                              // teach clock.h the real time
  refreshStatsIfDue(true);   // the clock just changed, so today's stats need recomputing right away
  sendOk(true);               // report success
}

// GET /api/stats -- the Dashboard tab's aggregate numbers (today's counts, the
// 7-day bar chart) plus how many students are currently present and how much
// flash the log file is using. Also doubles as the periodic "tick" that drives
// the stats refresh and old-log pruning, since the dashboard polls this often.
static void handleGetStats() {
  refreshStatsIfDue(false);   // only actually rescans if STATS_REFRESH_INTERVAL_MS has passed
  pruneOldLogsIfDue();        // only actually prunes if PRUNE_CHECK_INTERVAL_MS has passed

  int presentNow = 0;                                        // count how many students are currently checked in
  for (auto &s : students) if (s.present) presentNow++;

  JsonDocument doc;
  doc["totalStudents"]   = (int)students.size();    // size of the whole roster
  doc["presentNow"]      = presentNow;                // just counted above
  doc["scansToday"]      = gStats.scansToday;         // from the cached stats
  doc["acceptedToday"]   = gStats.acceptedToday;
  doc["rejectedToday"]   = gStats.rejectedToday;
  doc["checkinsToday"]   = gStats.checkinsToday;
  doc["checkoutsToday"]  = gStats.checkoutsToday;
  doc["totalScansAllTime"] = gStats.totalScansAllTime;
  doc["timeSynced"]      = isTimeSynced();             // so the UI knows whether these numbers are trustworthy
  doc["logsFileBytes"]   = (uint32_t)logsFileSizeBytes();   // for the Settings tab's storage-used display
  JsonArray last7 = doc["last7"].to<JsonArray>();      // the 7-day chart data, as a JSON array
  for (int i = 0; i < 7; i++) last7.add(gStats.last7[i]);   // copy each of the 7 day-buckets in order
  sendJson(doc);
}

// GET /api/recent -- the last 10 scans (from logs.h's RAM ring buffer), for the
// Dashboard tab's "recent activity" widget. Cheap to call often since it never
// touches flash.
static void handleGetRecent() {
  JsonDocument doc;
  JsonArray arr = doc["recent"].to<JsonArray>();   // doc.recent = [] -- an array of scan entries
  for (auto &e : getRecent()) {                       // the last 10 scans, newest first
    JsonObject o = arr.add<JsonObject>();               // one JSON object per entry
    writeLogJson(o, e);                                  // fill it in using the shared helper
  }
  sendJson(doc);
}

// GET /api/students?query=&limit= -- searches the roster by name/uid/group/id,
// used by both the Block tab (to find who to block) and the Individual tab (to
// find whose history to view). An empty query with the Block/Individual tabs'
// default limit effectively lists everyone.
static void handleGetStudents() {
  String query = server.hasArg("query") ? server.arg("query") : "";               // the search box's text, or empty
  int limit = server.hasArg("limit") ? server.arg("limit").toInt() : 50;          // how many results to return, default 50
  if (limit <= 0 || limit > 500) limit = 50;   // guard against a garbage or huge limit value

  JsonDocument doc;
  JsonArray arr = doc["students"].to<JsonArray>();      // doc.students = []
  for (Student *s : searchStudents(query, limit)) {       // every matching student, up to `limit`
    JsonObject o = arr.add<JsonObject>();
    writeStudentJson(o, *s);
  }
  sendJson(doc);
}

// GET /api/student?id=N -- fetch one student's full record by id (used once a
// search result is clicked on, to load their details/history).
static void handleGetStudent() {
  if (!server.hasArg("id")) { sendOk(false, "Missing id"); return; }   // the ?id=N query param is required
  Student *s = findStudentById((uint32_t) server.arg("id").toInt());     // look them up
  if (!s) { sendOk(false, "Student not found"); return; }                 // no such id
  JsonDocument doc;
  JsonObject o = doc["student"].to<JsonObject>();   // doc.student = {}
  writeStudentJson(o, *s);                             // fill it in
  sendJson(doc);
}

// DELETE /api/student?id=N -- the Individual tab's "remove student" action.
// Their past log entries are untouched (see storage.h's deleteStudentById()).
static void handleDeleteStudent() {
  if (!server.hasArg("id")) { sendOk(false, "Missing id"); return; }               // ?id=N is required
  bool ok = deleteStudentById((uint32_t) server.arg("id").toInt());                // try to delete
  sendOk(ok, ok ? nullptr : "Student not found");                                    // report the outcome
}

// POST /api/student/block?id=N  body: { minutes, hours, days }
// The Block tab's "Block" button. At least one of the three duration fields
// must be non-zero, or the request is rejected with a friendly message.
static void handleBlockStudent() {
  if (!server.hasArg("id")) { sendOk(false, "Missing id"); return; }               // ?id=N is required
  Student *s = findStudentById((uint32_t) server.arg("id").toInt());                 // look them up
  if (!s) { sendOk(false, "Student not found"); return; }                             // no such id

  JsonDocument body;
  DeserializationError err = deserializeJson(body, server.arg("plain"));   // parse the { minutes, hours, days } body
  if (err) { sendOk(false, "Bad request body"); return; }                    // malformed JSON

  unsigned long minutes = body["minutes"] | 0;   // default 0 for any field left out
  unsigned long hours   = body["hours"]   | 0;
  unsigned long days    = body["days"]    | 0;
  if (minutes == 0 && hours == 0 && days == 0) { sendOk(false, "Enter a block duration"); return; }   // nothing to apply

  blockStudent(*s, minutes, hours, days);   // actually apply the block

  JsonDocument doc;
  doc["ok"] = true;
  JsonObject o = doc["student"].to<JsonObject>();   // return the now-blocked student's updated state
  writeStudentJson(o, *s);
  sendJson(doc);
}

// POST /api/student/unblock?id=N -- the Block tab's "Unblock Now" button.
static void handleUnblockStudent() {
  if (!server.hasArg("id")) { sendOk(false, "Missing id"); return; }   // ?id=N is required
  Student *s = findStudentById((uint32_t) server.arg("id").toInt());     // look them up
  if (!s) { sendOk(false, "Student not found"); return; }                 // no such id
  unblockStudent(*s);                                                       // lift the block

  JsonDocument doc;
  doc["ok"] = true;
  JsonObject o = doc["student"].to<JsonObject>();   // return the now-unblocked student's state
  writeStudentJson(o, *s);
  sendJson(doc);
}

// POST /api/students/wait-for-card -- Settings tab's "Scan New Card" button:
// puts the RFID reader into capture mode (see attendance.h's startAddCardWait()).
static void handleWaitForCardStart() {
  startAddCardWait();   // flip the server-side state machine into "waiting"
  sendOk(true);
}

// GET /api/students/wait-for-card/status -- polled repeatedly by the Settings
// page while showing "waiting for card scan...", until the state becomes
// "captured" (at which point it also reports whether that UID happens to
// already belong to someone, so the UI can warn before the form is even shown).
static void handleWaitForCardStatus() {
  updateAddCardWait();   // lets a stale wait time out
  JsonDocument doc;
  if (gAddCardCaptured) {                                       // a card has been tapped and captured
    doc["state"] = "captured";
    doc["uid"] = gAddCardUid;                                     // which card, so the UI can display it
    Student *existing = findStudentByUid(gAddCardUid);             // check if it's already registered
    doc["alreadyRegistered"] = existing != nullptr;
    doc["existingName"] = existing ? existing->name : "";           // whose card it already is, if so
  } else if (gAddCardWaiting) {                                  // still waiting for a tap
    doc["state"] = "waiting";
  } else {                                                        // not in the add-card flow at all
    doc["state"] = "idle";
  }
  sendJson(doc);
}

// POST /api/students/wait-for-card/cancel -- lets the Settings page back out of
// "waiting for card" mode without registering anything.
static void handleWaitForCardCancel() {
  cancelAddCardWait();   // back out of the add-card flow without registering anything
  sendOk(true);
}

// POST /api/students  body: { name, phone, group } -- finishes the "Add Student"
// flow once a card has been captured. Deliberately uses the server-held
// gAddCardUid as the new student's card, NEVER a uid sent in the request body:
// a client could otherwise lie about which card it means, registering a
// student against a UID that was never actually scanned.
static void handlePostStudent() {
  if (!gAddCardCaptured || gAddCardUid.length() == 0) {     // no card has actually been tapped yet
    sendOk(false, "No card has been captured yet -- press \"Scan Card\" first");
    return;
  }
  if (findStudentByUid(gAddCardUid) != nullptr) {    // someone already has this exact card
    sendOk(false, "This card is already registered to another student");
    return;
  }

  JsonDocument body;
  DeserializationError err = deserializeJson(body, server.arg("plain"));   // parse the { name, phone, group } body
  if (err) { sendOk(false, "Bad request body"); return; }                    // malformed JSON

  String name  = sanitizeField(String((const char*)(body["name"]  | "")));   // clean each field, default to ""
  String phone = sanitizeField(String((const char*)(body["phone"] | "")));
  String group = sanitizeField(String((const char*)(body["group"] | "")));
  if (name.length() == 0) { sendOk(false, "Name is required"); return; }       // a name is mandatory

  Student s;
  s.id = nextStudentId++;        // assign the next sequential id, then bump the counter for next time
  s.uid = gAddCardUid;           // the server-held UID, never one the client could have supplied
  s.name = name;
  s.phone = phone;
  s.group = group;
  s.present = false;             // starts out checked-out
  s.lastScanAt = 0;              // never scanned yet
  s.blockedAt = 0;               // not blocked
  s.blockedUntil = 0;
  students.push_back(s);         // add the new student to the roster
  saveStudents();                 // persist the roster (with the new student) to flash

  cancelAddCardWait();   // back to idle, ready for the next "Add Student" press

  JsonDocument doc;
  doc["ok"] = true;
  JsonObject o = doc["student"].to<JsonObject>();   // return the newly created student
  writeStudentJson(o, students.back());               // the one we just pushed is the last element
  sendJson(doc);
}

// GET /api/logs?query=&studentId=&result=&limit=&offset= -- the paginated,
// filterable scan history behind both the Logs tab (any combination of filters)
// and the Individual tab (studentId pinned to one person, no other filters).
static void handleGetLogs() {
  String query = server.hasArg("query") ? server.arg("query") : "";                                   // free-text filter, or none
  uint32_t studentId = server.hasArg("studentId") ? (uint32_t) server.arg("studentId").toInt() : 0;   // pinned student, or 0 for any
  String result = server.hasArg("result") ? server.arg("result") : "";                                 // result-type filter, or none
  int limit  = server.hasArg("limit")  ? server.arg("limit").toInt()  : 50;                            // page size, default 50
  int offset = server.hasArg("offset") ? server.arg("offset").toInt() : 0;                              // how many to skip, default 0
  if (limit <= 0 || limit > 200) limit = 50;   // guard against a garbage or huge limit value
  if (offset < 0) offset = 0;                    // guard against a negative offset

  int total = 0;                                                            // filled in by queryLogs() below
  auto page = queryLogs(query, studentId, result, limit, offset, total);    // do the actual filtering/paging

  JsonDocument doc;
  doc["total"] = total;   // total matching rows, so the UI can show "page X of Y"
  JsonArray arr = doc["logs"].to<JsonArray>();      // doc.logs = []
  for (auto &e : page) {                               // just this page's worth of entries
    JsonObject o = arr.add<JsonObject>();
    writeLogJson(o, e);
  }
  sendJson(doc);
}

// POST /api/logs/clear -- Settings tab's "Clear All Logs" button. Permanent and
// immediate; there's no undo once this is called.
static void handlePostLogsClear() {
  clearAllLogs();   // wipe the log file and reset every in-RAM view of it
  sendOk(true);
}

// Catch-all for any path that isn't one of the routes registered below.
static void handleNotFound() {
  server.send(404, "text/plain", "Not found");   // plain 404 for any unmatched path
}

// Registers every route with the WebServer library and starts listening.
// Called once from setup(). Note that the ESP32 WebServer library routes purely
// by exact path + method -- there's no true "/api/student/:id" path-parameter
// support, which is why the student/log id is passed as a query string
// (?id=N) instead and read back out with server.arg("id") in each handler.
void initWebServer() {
  server.on("/", HTTP_GET, handleRoot);                                        // the dashboard page itself

  server.on("/api/status", HTTP_GET, handleGetStatus);                        // device identity/connection check
  server.on("/api/time", HTTP_POST, handlePostTime);                          // browser-clock sync
  server.on("/api/stats", HTTP_GET, handleGetStats);                          // dashboard aggregate numbers
  server.on("/api/recent", HTTP_GET, handleGetRecent);                        // last 10 scans

  server.on("/api/students", HTTP_GET, handleGetStudents);                    // search/list students
  server.on("/api/students", HTTP_POST, handlePostStudent);                   // finish registering a new student
  server.on("/api/student", HTTP_GET, handleGetStudent);                      // fetch one student
  server.on("/api/student", HTTP_DELETE, handleDeleteStudent);                // remove one student
  server.on("/api/student/block", HTTP_POST, handleBlockStudent);             // place a block
  server.on("/api/student/unblock", HTTP_POST, handleUnblockStudent);         // lift a block

  server.on("/api/students/wait-for-card", HTTP_POST, handleWaitForCardStart);          // start the add-card wait
  server.on("/api/students/wait-for-card/status", HTTP_GET, handleWaitForCardStatus);   // poll its progress
  server.on("/api/students/wait-for-card/cancel", HTTP_POST, handleWaitForCardCancel);  // cancel the wait

  server.on("/api/logs", HTTP_GET, handleGetLogs);                           // paginated/filterable scan history
  server.on("/api/logs/clear", HTTP_POST, handlePostLogsClear);              // wipe all history

  server.onNotFound(handleNotFound);   // anything else gets a plain 404
  server.begin();                       // start actually listening for connections
}
