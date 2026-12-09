/*
  =====================================================================================
   clock.h -- the device's idea of "real" wall-clock time, synced from the browser
  =====================================================================================
  This Access Point has no internet (so no NTP) and no RTC chip. The only source of
  real date/time it has is whichever phone/laptop opens the dashboard: the web page
  reads its own clock and POSTs it to /api/time once on load (and again periodically),
  and we remember the difference between that and our own millis() counter.

  Everything elsewhere that needs "now" as a real epoch-millisecond timestamp (logs,
  block expiry, today/last-7-days stats) calls nowMs() rather than millis() directly.

  While nothing has synced yet, nowMs() returns -1 and isTimeSynced() is false --
  callers treat that as "don't know", and for anything security-relevant (blocks) they
  err on the side of still-blocked until a real time is known again.
  =====================================================================================
*/
#pragma once           // include this header only once per translation unit
#include <Arduino.h>    // for millis(), double, etc.

// --------------------------------- module state ---------------------------------
// millis() is the ESP32's own "seconds since boot" clock (as milliseconds) -- it always
// works, but resets to 0 every reboot and knows nothing about the real calendar date.
// gTimeOffsetMs is the gap between that and the real world: once we know it, real time
// is just "millis() + gTimeOffsetMs" forever after (until the next reboot).
static double gTimeOffsetMs = 0;       // epochMs = millis() + gTimeOffsetMs
static bool   gTimeSynced   = false;   // false until syncTime() has been called at least once
static int    gTzOffsetMin  = 0;       // browser's Date.getTimezoneOffset(), for local day-boundaries

// Has any browser synced its clock with us since the last boot?
bool isTimeSynced() { return gTimeSynced; }   // just reports the flag syncTime() sets

// Real epoch milliseconds right now (the same kind of number JavaScript's Date.now()
// returns), or -1 if we don't know yet -- callers must check this before trusting it.
double nowMs() {
  if (!gTimeSynced) return -1.0;                  // no browser has told us the real time yet -> "unknown"
  return (double)millis() + gTimeOffsetMs;        // uptime + the offset learned in syncTime() = real time
}

// Epoch ms shifted into the browser's local timezone, purely for bucketing into
// calendar days (today / last 7 days) -- never used for anything persisted.
double nowMsLocal() {
  double n = nowMs();                                    // start from the real (UTC-ish) "now"
  if (n < 0) return -1.0;                                // propagate "unknown" if the clock isn't synced
  return n - ((double)gTzOffsetMin * 60000.0);           // shift by the timezone offset, in ms
}

// Same shift as above, but for an arbitrary already-known timestamp (e.g. a log
// entry's epochMs) rather than "right now".
double toLocalMs(double epochMs) {
  return epochMs - ((double)gTzOffsetMin * 60000.0);   // minutes -> ms, then subtract the offset
}

// Which calendar day (days since epoch, in the browser's local timezone) a given
// real epoch-ms timestamp falls on. Used to bucket "today" and "last 7 days": two
// timestamps are "the same day" exactly when dayIndexOf() returns the same number.
long dayIndexOf(double epochMs) {
  return (long)floor(toLocalMs(epochMs) / 86400000.0);   // 86,400,000 ms in a day
}

// Called from web_server.h's POST /api/time handler every time a browser reports its
// own clock. Recomputes the offset from scratch each time, so the device's notion of
// "now" stays correct even if it drifts slightly between syncs.
void syncTime(double epochMs, int tzOffsetMin) {
  gTimeOffsetMs = epochMs - (double)millis();   // store the gap between "real time" and "our uptime"
  gTzOffsetMin  = tzOffsetMin;                  // remember the browser's timezone offset too
  gTimeSynced   = true;                          // from now on, nowMs()/isTimeSynced() report real data
}
