/*
  =====================================================================================
   logs.h -- the scan history: an append-only CSV file on LittleFS, plus fast caches
  =====================================================================================
  Every scan (accepted or rejected) is appended as one line to /logs.csv:

      epochMs,uid,studentId,name,group,action,result

  name/group are copied in at the moment of the scan (not looked up later), so a
  student's history still reads correctly even if they're later removed from the
  roster. A CSV file, rather than one big JSON array, is used on purpose: appending
  one line never requires reading or rewriting the rest of the (potentially large)
  file, which a JSON array would.

  Three different views are kept, each cheap in its own way:
    - gRecent     a tiny RAM ring buffer of the last 10 scans, for the dashboard's
                  "recent activity" widget -- always instant, no file access.
    - gStats      aggregate counters (today, last 7 days, present count) recomputed
                  from the file every STATS_REFRESH_INTERVAL_MS, not on every request.
    - queryLogs() a full linear scan of the file, for the History and Individual tabs,
                  which are opened occasionally, not polled.

  Retention: pruneOldLogsIfDue() rewrites the file to drop lines older than
  LOG_RETENTION_DAYS, but only once the clock has synced (see clock.h) -- it would
  rather keep a few extra days of data than risk deleting recent data under a wrong
  clock.
  =====================================================================================
*/
#pragma once             // include this header only once
#include <Arduino.h>      // String, millis(), etc.
#include <LittleFS.h>     // the flash filesystem this file reads/writes logs.csv on
#include <vector>         // std::vector<LogEntry>, used by getRecent()/queryLogs()
#include "config.h"       // LOGS_FILE/LOGS_TMP_FILE paths, RESULT_*/ACTION_* strings, timing constants
#include "clock.h"        // isTimeSynced()/nowMs()/dayIndexOf(), used for "today"/"last 7 days" bucketing

struct LogEntry {
  double epochMs;        // when the scan happened, as real epoch milliseconds
  String uid;            // the card's UID (even for an unknown card)
  uint32_t studentId;   // 0 = unknown card
  String name;          // "" for an unknown card
  String group;          // the student's academic group at the time of the scan
  String action;        // "checkin" / "checkout" / ""
  String result;        // "accepted" / "rejected_unknown" / "rejected_blocked"
};

// ----------------------------- recent-10 ring buffer -----------------------------
// A fixed-size circular buffer: the dashboard's "last 10 scans" widget reads this
// instead of the file, so it's instant and never touches flash.
#define RECENT_CAP 10          // how many recent scans the ring buffer holds
LogEntry gRecent[RECENT_CAP];   // the fixed-size array backing the ring
int gRecentCount = 0;   // how many of gRecent[] are valid (climbs to RECENT_CAP, then stays there)
int gRecentHead  = 0;   // index the *next* entry will be written to (wraps around)

// Writes one entry into the ring, overwriting the oldest slot once it's full.
static void pushRecent(const LogEntry &e) {
  gRecent[gRecentHead] = e;                           // write the new entry into the current head slot
  gRecentHead = (gRecentHead + 1) % RECENT_CAP;        // advance the head, wrapping back to 0 at the end
  if (gRecentCount < RECENT_CAP) gRecentCount++;       // count grows until the ring is full, then stays put
}

// Reads the ring back out in most-recent-first order (newest scan at index 0),
// which is the order the dashboard wants to display them in.
std::vector<LogEntry> getRecent() {
  std::vector<LogEntry> out;                          // the result, newest-first
  for (int i = 0; i < gRecentCount; i++) {              // walk backwards from the most recently written slot
    int idx = (gRecentHead - 1 - i + RECENT_CAP * 2) % RECENT_CAP;   // wrap-safe "head - 1 - i" index
    out.push_back(gRecent[idx]);                          // copy that slot's entry into the result
  }
  return out;                                          // up to RECENT_CAP entries, newest first
}

// ----------------------------- stats cache -----------------------------
// Aggregate numbers the Dashboard tab shows (today's counts, the 7-day bar chart).
// Recomputing these by scanning the whole log file on every page load would get
// slower as history grows, so they're cached here and only refreshed periodically
// (see refreshStatsIfDue) or bumped incrementally as new scans come in.
struct StatsCache {
  unsigned long computedAtMillis = 0;   // millis() timestamp of the last full rescan
  int scansToday     = 0;    // every scan today, accepted or rejected
  int acceptedToday  = 0;    // accepted scans today
  int rejectedToday  = 0;    // rejected scans today (unknown card or blocked)
  int checkinsToday  = 0;    // accepted scans today that were a check-in
  int checkoutsToday = 0;    // accepted scans today that were a check-out
  int totalScansAllTime = 0;   // every scan ever recorded, across all of history
  int last7[7] = {0,0,0,0,0,0,0};   // [6] = today, [0] = 6 days ago; accepted scans per day
};
StatsCache gStats;   // the single, currently-live stats cache every handler reads from

// ----------------------------- CSV encode/decode -----------------------------
// Turns one LogEntry into the single line that gets appended to /logs.csv.
// Field order here MUST match csvDecodeLine()'s parsing below.
static String csvEncodeLine(const LogEntry &e) {
  String line;                           // the line being built up
  line.reserve(80);                       // pre-allocate roughly enough space, to avoid repeated reallocation
  line += String(e.epochMs, 0);           // timestamp first, with 0 decimal places (it's already whole ms)
  line += ','; line += e.uid;             // then the card UID
  line += ','; line += String(e.studentId);   // then the numeric student id (0 if unknown)
  line += ','; line += e.name;            // then the name snapshot
  line += ','; line += e.group;           // then the group snapshot
  line += ','; line += e.action;          // then the action (checkin/checkout/empty)
  line += ','; line += e.result;          // and finally the result
  return line;                            // the finished comma-separated line, ready to append
}

// Parses one CSV line back into a LogEntry. Returns false (and leaves `out`
// untouched) if the line doesn't have all 7 fields -- e.g. a half-written line
// left behind by a power loss mid-write, so a corrupt line is just skipped.
static bool csvDecodeLine(const String &line, LogEntry &out) {
  // 7 comma-separated fields: epochMs,uid,studentId,name,group,action,result
  int idx[7]; int found = 0;      // idx[] will hold the position of each of the first 6 commas
  int from = 0;                     // where to start searching for the next comma
  for (int i = 0; i < 6; i++) {       // there are 6 commas separating the 7 fields
    int c = line.indexOf(',', from);   // find the next comma after `from`
    if (c < 0) return false;            // fewer than 6 commas -- malformed line, bail out
    idx[i] = c;                          // remember where this comma is
    from = c + 1;                        // next search starts right after it
  }
  out.epochMs   = line.substring(0, idx[0]).toDouble();                      // field 1: up to the 1st comma
  out.uid       = line.substring(idx[0] + 1, idx[1]);                        // field 2: between commas 1 and 2
  out.studentId = (uint32_t) line.substring(idx[1] + 1, idx[2]).toInt();     // field 3
  out.name      = line.substring(idx[2] + 1, idx[3]);                        // field 4
  out.group     = line.substring(idx[3] + 1, idx[4]);                        // field 5
  out.action    = line.substring(idx[4] + 1, idx[5]);                        // field 6
  out.result    = line.substring(idx[5] + 1);                                // field 7: everything after the last comma
  out.result.trim();                                                          // drop any trailing \r left by readStringUntil('\n')
  return true;                                                                 // successfully parsed all 7 fields
}

// ----------------------------- append -----------------------------
// Cheaply updates gStats for a single freshly-appended entry, instead of
// rescanning the whole file. Only bumps the running cache when the new entry
// actually lands in "today"'s bucket under the cache's own last-known notion of
// today; a full rescan (refreshStatsIfDue) corrects anything a day-rollover
// would otherwise miss (e.g. the clock ticking past midnight between refreshes).
static void bumpStatsForNewEntry(const LogEntry &e) {
  if (!isTimeSynced()) return;                       // no real clock yet -- can't tell if this is "today"
  long today = dayIndexOf(nowMs());                   // which calendar day is "today" right now
  long entryDay = dayIndexOf(e.epochMs);               // which calendar day this scan happened on
  gStats.totalScansAllTime++;                          // every scan counts toward the all-time total
  if (entryDay == today) {                              // only bump the "today" buckets if it really is today
    gStats.scansToday++;
    if (e.result == RESULT_ACCEPTED) {
      gStats.acceptedToday++;
      if (e.action == ACTION_CHECKIN) gStats.checkinsToday++;
      else if (e.action == ACTION_CHECKOUT) gStats.checkoutsToday++;
      gStats.last7[6]++;   // index 6 of last7[] is always "today"
    } else {
      gStats.rejectedToday++;
    }
  }
}

// The single entry point every scan result (accepted or rejected) gets recorded
// through. Appends the CSV line to flash (the permanent record), then updates
// both in-RAM views (the recent-10 ring and the stats cache) so the dashboard
// reflects this scan immediately, without waiting for the next periodic refresh.
void appendLog(double epochMs, const String &uid, uint32_t studentId, const String &name,
               const String &group, const String &action, const String &result) {
  LogEntry e{epochMs, uid, studentId, name, group, action, result};   // bundle the args into one struct

  File f = LittleFS.open(LOGS_FILE, "a");   // "a" = append -- never rewrites existing content
  if (f) {                                    // only write if the file actually opened
    f.println(csvEncodeLine(e));                // write the line, followed by a newline
    f.close();                                  // flush and release the file handle
  }
  pushRecent(e);                              // update the RAM ring buffer immediately
  bumpStatsForNewEntry(e);                    // update the RAM stats cache immediately
}

// ----------------------------- full rescan (stats + recent backfill) -----------------------------
// Recomputes gStats from scratch by reading the entire log file -- the authoritative
// correction to whatever bumpStatsForNewEntry() has been doing incrementally.
// `force=false` (the normal case, called every loop() iteration) only actually does
// the rescan once STATS_REFRESH_INTERVAL_MS has elapsed; `force=true` (e.g. after
// clearAllLogs()) always rescans immediately.
void refreshStatsIfDue(bool force) {
  if (!force && millis() - gStats.computedAtMillis < STATS_REFRESH_INTERVAL_MS) return;   // not due yet -- skip
  gStats.computedAtMillis = millis();   // mark "checked just now" even if we end up with an empty result below

  StatsCache fresh;                       // build the new numbers from scratch, into a fresh struct
  fresh.computedAtMillis = millis();       // stamp the fresh copy too

  if (!LittleFS.exists(LOGS_FILE)) { gStats = fresh; return; }   // no log file yet -- stats are all zero
  File f = LittleFS.open(LOGS_FILE, "r");                         // open for reading
  if (!f) { gStats = fresh; return; }                              // couldn't open it -- fall back to all zero

  double today = isTimeSynced() ? (double)dayIndexOf(nowMs()) : 0;   // today's day-index, or 0 if clock unknown

  while (f.available()) {                        // read the file line by line until EOF
    String line = f.readStringUntil('\n');          // grab one line (up to the next newline)
    line.trim();                                     // drop stray whitespace/\r
    if (line.length() == 0) continue;                // skip blank lines
    LogEntry e;
    if (!csvDecodeLine(line, e)) continue;           // skip lines that fail to parse (corrupted/partial)

    fresh.totalScansAllTime++;                       // every valid line counts toward the all-time total
    if (!isTimeSynced()) continue;                   // can't bucket by day without a real clock -- stop here for this line

    long entryDay = dayIndexOf(e.epochMs);             // which calendar day this entry falls on
    long diff = (long)today - entryDay;                // how many days ago that was (0 = today)
    if (diff == 0) {                                     // it's today's entry
      fresh.scansToday++;
      if (e.result == RESULT_ACCEPTED) {
        fresh.acceptedToday++;
        if (e.action == ACTION_CHECKIN) fresh.checkinsToday++;
        else if (e.action == ACTION_CHECKOUT) fresh.checkoutsToday++;
      } else {
        fresh.rejectedToday++;
      }
    }
    if (diff >= 0 && diff < 7 && e.result == RESULT_ACCEPTED) {   // within the last 7 days, and accepted
      fresh.last7[6 - diff]++;   // diff=0 (today) -> index 6, diff=6 (6 days ago) -> index 0
    }
  }
  f.close();          // done reading, release the file handle
  gStats = fresh;      // atomically swap in the freshly computed numbers
}

// Populates the recent-10 ring buffer from the tail of the file -- called once at
// boot so the dashboard isn't empty right after a reboot. Simply replays every
// line in file order; pushRecent() naturally keeps only the last 10 once done.
void backfillRecentFromFile() {
  if (!LittleFS.exists(LOGS_FILE)) return;      // no log file yet -- nothing to backfill
  File f = LittleFS.open(LOGS_FILE, "r");        // open for reading
  if (!f) return;                                 // couldn't open it -- give up quietly
  while (f.available()) {                          // read every line in the file, in order
    String line = f.readStringUntil('\n');
    line.trim();
    if (line.length() == 0) continue;               // skip blank lines
    LogEntry e;
    if (csvDecodeLine(line, e)) pushRecent(e);       // push it into the ring; older entries fall off naturally
  }
  f.close();   // done reading, release the file handle
}

// ----------------------------- query / pagination (History + Individual tabs) -----------------------------
// Scans the whole file, keeping only lines that match the filter, newest-first,
// then returns the [offset, offset+limit) slice. Intended for occasional admin-page
// use, not for polling every second.
// Used by the Logs tab (free-text query + result filter) and the Individual tab
// (studentIdFilter pinned to one student, everything else else about them).
// `offset`/`limit` implement simple pagination: the caller asks for page N by
// passing offset = N * limit.
std::vector<LogEntry> queryLogs(const String &query, uint32_t studentIdFilter,
                                 const String &resultFilter, int limit, int offset,
                                 int &totalMatchesOut) {
  std::vector<LogEntry> all;             // every line that matches the filters, in file order
  totalMatchesOut = 0;                     // default, in case we return early below
  if (!LittleFS.exists(LOGS_FILE)) return {};   // no log file -- nothing to return
  File f = LittleFS.open(LOGS_FILE, "r");         // open for reading
  if (!f) return {};                                // couldn't open it -- nothing to return

  String q = query; q.toLowerCase();     // lowercase the search query once, up front

  while (f.available()) {                  // read every line in the file
    String line = f.readStringUntil('\n');
    line.trim();
    if (line.length() == 0) continue;        // skip blank lines
    LogEntry e;
    if (!csvDecodeLine(line, e)) continue;   // skip lines that fail to parse

    // Apply each active filter; a line failing any of them is skipped entirely.
    if (studentIdFilter != 0 && e.studentId != studentIdFilter) continue;   // wrong student
    if (resultFilter.length() > 0 && e.result != resultFilter) continue;    // wrong result type
    if (q.length() > 0) {                                                      // a text query was given
      String name = e.name; name.toLowerCase();
      String uid = e.uid; uid.toLowerCase();
      String group = e.group; group.toLowerCase();
      bool idMatch = (e.studentId != 0) && (String(e.studentId) == q);
      if (name.indexOf(q) < 0 && uid.indexOf(q) < 0 && group.indexOf(q) < 0 && !idMatch) continue;   // no field matches
    }

    all.push_back(e);                                 // this line passed every active filter
    if (all.size() > 4000) all.erase(all.begin());  // hard safety cap on RAM use
  }
  f.close();   // done reading, release the file handle

  totalMatchesOut = all.size();   // lets the dashboard show "showing X of Y results"
  std::vector<LogEntry> page;       // just the slice the caller actually asked for
  // newest first: walk backwards from the end of `all`, skipping `offset` matches
  int n = all.size();
  for (int i = n - 1 - offset; i >= 0 && (int)page.size() < limit; i--) {
    page.push_back(all[i]);   // copy this match into the result page
  }
  return page;   // the requested page, newest-first
}

// ----------------------------- retention / clearing -----------------------------
static unsigned long gLastPruneCheckMillis = 0;   // millis() of the last time pruning was checked/run

// Rewrites /logs.csv keeping only lines newer than LOG_RETENTION_DAYS, by streaming
// through the old file line-by-line into a temp file and only copying lines that
// should survive -- this avoids ever holding the whole (potentially large) log file
// in RAM at once. Runs at most once every PRUNE_CHECK_INTERVAL_MS, and never at all
// until the clock has synced (so it never guesses at "old" using an unknown clock).
void pruneOldLogsIfDue() {
  if (millis() - gLastPruneCheckMillis < PRUNE_CHECK_INTERVAL_MS && gLastPruneCheckMillis != 0) return;   // too soon -- skip
  gLastPruneCheckMillis = millis();         // mark "checked just now"
  if (!isTimeSynced()) return;             // don't guess at "old" without a real clock
  if (!LittleFS.exists(LOGS_FILE)) return;   // nothing to prune

  double cutoff = nowMs() - ((double)LOG_RETENTION_DAYS * 86400000.0);   // anything older than this gets dropped

  File in = LittleFS.open(LOGS_FILE, "r");       // the existing log file, read-only
  if (!in) return;                                 // couldn't open it -- give up
  File out = LittleFS.open(LOGS_TMP_FILE, "w");   // a fresh scratch file to write survivors into
  if (!out) { in.close(); return; }                  // couldn't open the scratch file -- give up

  bool droppedAny = false;                // tracks whether anything actually needed trimming
  while (in.available()) {                  // stream through the old file line by line
    String line = in.readStringUntil('\n');
    line.trim();
    if (line.length() == 0) continue;         // skip blank lines
    LogEntry e;
    if (!csvDecodeLine(line, e)) continue;    // skip lines that fail to parse
    if (e.epochMs < cutoff) { droppedAny = true; continue; }   // too old -> drop it
    out.println(line);                                          // still within range -> keep it
  }
  in.close();    // done reading the old file
  out.close();   // done writing the scratch file

  // Only swap files if something was actually trimmed -- avoids a pointless
  // delete+rename (and its flash wear) when nothing needed pruning.
  if (droppedAny) {
    LittleFS.remove(LOGS_FILE);                      // delete the old (too-large) file
    LittleFS.rename(LOGS_TMP_FILE, LOGS_FILE);        // the trimmed scratch file takes its place
  } else {
    LittleFS.remove(LOGS_TMP_FILE);                   // nothing changed -- just discard the scratch copy
  }
}

// Settings tab's "Clear All Logs" button: wipes the scan history permanently and
// resets every in-RAM view of it (the recent-10 ring and the stats cache) to empty.
void clearAllLogs() {
  if (LittleFS.exists(LOGS_FILE)) LittleFS.remove(LOGS_FILE);   // delete the log file, if it exists
  gRecentCount = 0;   // the recent-10 ring is now empty
  gRecentHead = 0;    // reset the write position back to the start
  refreshStatsIfDue(true);   // force=true: rebuild the (now-empty) stats immediately
}

// How many bytes /logs.csv currently takes up -- shown in Settings as a rough
// "storage used" indicator.
size_t logsFileSizeBytes() {
  if (!LittleFS.exists(LOGS_FILE)) return 0;   // no file yet -- 0 bytes used
  File f = LittleFS.open(LOGS_FILE, "r");        // open just to ask its size
  if (!f) return 0;                                // couldn't open it -- report 0
  size_t sz = f.size();                             // the file's size in bytes
  f.close();                                        // release the file handle
  return sz;                                        // hand the size back to the caller
}
