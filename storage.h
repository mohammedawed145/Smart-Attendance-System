/*
  =====================================================================================
   storage.h -- the student roster, kept on the ESP32's flash (LittleFS)
  =====================================================================================
  One JSON file, /students.json, holds every registered student: their RFID card UID,
  name, phone, academic group, whether they're currently checked in, and their block
  status. It's small (a few hundred students at most), so it's simply read into RAM at
  boot and rewritten whenever something changes -- same approach as logs.h takes for
  settings-sized data, just not the (much bigger, append-only) scan history.
  =====================================================================================
*/
#pragma once                // include this header only once
#include <Arduino.h>         // String, uint32_t, etc.
#include <LittleFS.h>        // the flash filesystem this file saves/loads students.json on
#include <ArduinoJson.h>     // JsonDocument/JsonArray/JsonObject used to (de)serialize the roster
#include <vector>            // std::vector<Student>, the in-RAM roster container
#include "config.h"          // STUDENTS_FILE path
#include "clock.h"           // isTimeSynced()/nowMs(), used by isStudentBlocked()

// ----------------------------- data model -----------------------------
// One of these exists in RAM for every registered student, mirrored to
// /students.json on flash. This is the single source of truth: attendance.h reads
// and flips `present`/`blockedUntil` directly on the entries in the `students` vector
// below, and web_server.h reads the same vector to answer the dashboard's API calls.
struct Student {
  uint32_t id;              // small sequential number assigned when the student is added
                             // (1, 2, 3, ...) -- used as the "ID" you search by in the UI
  String   uid;              // RFID card UID, as uppercase hex, e.g. "04A3F2C1" -- this is
                              // what actually gets matched against when a card is scanned
  String   name;            // full name, as typed in the Add Student form
  String   phone;           // mobile number, as typed in the Add Student form
  String   group;          // academic group / class
  bool     present;        // toggles each accepted scan: false=checked out, true=checked in
  double   lastScanAt;     // epoch ms of their most recent accepted scan, 0 = never scanned
  double   blockedAt;      // epoch ms the block was placed, 0 = not blocked
  double   blockedUntil;   // epoch ms the block lifts, 0 = not blocked
};

// The entire roster, loaded into RAM once at boot (see initStorage()) and kept in sync
// with /students.json by saveStudents() every time something about a student changes.
std::vector<Student> students;   // the whole in-RAM roster
uint32_t nextStudentId = 1;   // the id the *next* new student will be given

// Keeps commas/newlines out of free-text fields so logs.csv never needs quoting: since
// each scan is logged as a plain comma-separated line with the student's name/group
// copied straight in, a comma typed into a name could otherwise corrupt the CSV layout.
static String sanitizeField(const String &in) {
  String out = in;                 // work on a copy, leave the caller's string untouched
  out.replace(",", " ");           // a comma would be mistaken for a CSV field separator
  out.replace("\n", " ");          // a newline would be mistaken for a new CSV line
  out.replace("\r", " ");          // same idea, for Windows-style line endings
  out.trim();                      // drop leading/trailing whitespace
  return out;                      // the cleaned-up string, safe to store in a CSV line
}

// ----------------------------- students I/O -----------------------------
// Serializes the whole `students` vector to /students.json. Called every time a
// student is added, removed, blocked/unblocked, or checks in/out -- the roster is
// small, so simply rewriting the whole file each time is cheap and keeps the code simple.
void saveStudents() {
  JsonDocument doc;                                   // an empty JSON document to build up
  doc["nextId"] = nextStudentId;                        // remember the next-id counter too, so it survives a reboot
  JsonArray arr = doc["students"].to<JsonArray>();      // doc.students = [] -- an array to hold every student
  for (auto &s : students) {                             // walk the in-RAM roster, one student at a time
    JsonObject o = arr.add<JsonObject>();                 // append a new {} object to the array
    o["id"]           = s.id;                              // copy each field of the struct into the JSON object
    o["uid"]           = s.uid;
    o["name"]          = s.name;
    o["phone"]         = s.phone;
    o["group"]         = s.group;
    o["present"]       = s.present;
    o["lastScanAt"]    = s.lastScanAt;
    o["blockedAt"]     = s.blockedAt;
    o["blockedUntil"]  = s.blockedUntil;
  }
  File f = LittleFS.open(STUDENTS_FILE, "w");    // "w" = open for writing, replacing any existing content
  if (!f) return;                                 // couldn't open the file (e.g. flash error) -- give up quietly
  serializeJson(doc, f);                           // write the JSON document's text straight to the file
  f.close();                                       // flush and release the file handle
}

// Reads /students.json back into the `students` vector. Called once at boot. If the
// file doesn't exist yet (very first boot ever), it creates an empty one so every
// later LittleFS.exists() check behaves consistently.
void loadStudents() {
  students.clear();                               // start from an empty roster
  if (!LittleFS.exists(STUDENTS_FILE)) {           // first boot ever -- the file hasn't been created yet
    saveStudents();                                 // write an empty one now, so later code can rely on it existing
    return;                                          // nothing to load this time
  }
  File f = LittleFS.open(STUDENTS_FILE, "r");    // "r" = open for reading
  if (!f) return;                                 // couldn't open it -- bail out with an empty roster
  JsonDocument doc;                                // where the parsed JSON will live
  DeserializationError err = deserializeJson(doc, f);   // parse the file's JSON text into `doc`
  f.close();                                       // done reading, release the file handle
  if (err) return;   // a corrupted file is treated as "no students" rather than crashing

  nextStudentId = doc["nextId"] | 1;              // restore the id counter (default 1 if missing)
  JsonArray arr = doc["students"].as<JsonArray>();   // the array of student objects we saved earlier
  for (JsonObject o : arr) {                        // rebuild one Student struct per JSON object
    Student s;
    // The `| default` pattern is ArduinoJson's way of saying "use this value, or the
    // given default if the key is missing/null" -- it makes loading forward-compatible
    // with slightly older or newer versions of this same JSON file.
    s.id           = o["id"]          | 0;                        // numeric fields: `|` gives a fallback if missing
    s.uid          = String((const char*)(o["uid"]  | ""));       // string fields need an explicit cast + wrap in String()
    s.name         = String((const char*)(o["name"] | ""));
    s.phone        = String((const char*)(o["phone"]| ""));
    s.group        = String((const char*)(o["group"]| ""));
    s.present      = o["present"]     | false;                    // boolean field, default false (checked out)
    s.lastScanAt   = o["lastScanAt"]  | 0.0;                       // timestamp fields default to 0 (never happened)
    s.blockedAt    = o["blockedAt"]   | 0.0;
    s.blockedUntil = o["blockedUntil"]| 0.0;
    students.push_back(s);                                          // add the finished struct to the roster
  }
}

// ----------------------------- lookups -----------------------------
// The hot path: called every single time a card is scanned (attendance.h) to find out
// who it belongs to, if anyone. Returns a pointer straight into the `students` vector
// so the caller can flip `present` etc. on the real record, not a copy.
Student* findStudentByUid(const String &uid) {
  for (auto &s : students) if (s.uid == uid) return &s;   // first (and only) match wins -- UIDs are unique
  return nullptr;                                            // no student has this card
}

// Used by every API route that takes an "id" query parameter (view/block/unblock/delete).
Student* findStudentById(uint32_t id) {
  for (auto &s : students) if (s.id == id) return &s;   // scan the roster for a matching id
  return nullptr;                                          // no student has this id
}

// Case-insensitive substring match against name, group, uid, or the numeric id --
// used by the Block and Individual tabs' search boxes.
static String toLowerCopy(const String &in) {
  String out = in;         // copy, so the caller's original string (and its case) is untouched
  out.toLowerCase();        // lowercase the copy in place
  return out;               // hand back the lowercased copy
}

// Returns pointers to every student whose name, group, UID, or numeric id contains
// `query` (case-insensitive), up to `limit` results. An empty query matches everyone,
// which is intentionally allowed (not currently used that way by the UI, but harmless).
std::vector<Student*> searchStudents(const String &query, int limit) {
  std::vector<Student*> out;                    // collects pointers to every matching student
  String q = toLowerCopy(query);                 // lowercase once, up front, instead of on every comparison
  for (auto &s : students) {                       // check every student in the roster
    bool match = q.length() == 0                    // an empty query matches everyone
      || toLowerCopy(s.name).indexOf(q) >= 0          // substring match on name
      || toLowerCopy(s.uid).indexOf(q) >= 0            // substring match on card UID
      || toLowerCopy(s.group).indexOf(q) >= 0           // substring match on academic group
      || String(s.id) == q;                              // exact match on the numeric id
    if (match) {
      out.push_back(&s);                              // remember this student
      if ((int)out.size() >= limit) break;   // stop early once we have enough matches
    }
  }
  return out;                                   // every matching student, up to `limit` of them
}

// Removes a student from the roster entirely (used by the Individual tab's trash-can
// button). Their past scans are NOT removed from logs.csv -- see logs.h's header
// comment for why that's safe (the name/group were copied into each log line already).
bool deleteStudentById(uint32_t id) {
  for (size_t i = 0; i < students.size(); i++) {    // find the student's position in the vector
    if (students[i].id == id) {
      students.erase(students.begin() + i);           // remove that one entry, shifting the rest down
      saveStudents();                                  // persist the updated (shorter) roster to flash
      return true;                                      // deletion succeeded
    }
  }
  return false;   // no student with this id was found -- nothing was deleted
}

// true if this student is currently blocked. While the clock hasn't synced yet,
// any student who was ever blocked (blockedUntil > 0) is treated as still blocked --
// erring on the safe side rather than letting a block silently lapse after a reboot.
bool isStudentBlocked(const Student &s) {
  if (s.blockedUntil <= 0) return false;         // never blocked / explicitly unblocked
  if (!isTimeSynced()) return true;              // can't check the expiry safely yet -> stay blocked
  return nowMs() < s.blockedUntil;               // normal case: compare real timestamps
}

// ----------------------------- storage bring-up -----------------------------
// Called once from setup() before anything else touches the roster.
void initStorage() {
  // `true` auto-formats LittleFS the very first time it's used, so no extra
  // "upload a filesystem image" step is required before the first boot.
  LittleFS.begin(true);   // mount the flash filesystem (format it first if it's blank/corrupt)
  loadStudents();          // read the roster into RAM, now that the filesystem is ready
}
