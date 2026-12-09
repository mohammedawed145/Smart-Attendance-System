/*
  =====================================================================================
   attendance.h -- what happens when a card is scanned
  =====================================================================================
  Two very different things can be waiting for the next card read:

    1. Normal operation: look the UID up against the roster.
         - not found             -> rejected_unknown, red LED, logged
         - found, blocked        -> rejected_blocked,  red LED, logged
         - found, not blocked    -> toggles present/absent (check-in / check-out),
                                     accepted, green LED, logged

    2. "Add Student" capture mode, started from the Settings tab: the very next card
       read is captured as a *pending* UID instead of being treated as an attendance
       scan, so the web page can show the registration form (name/phone/group) for it.

  A short debounce (SCAN_DEBOUNCE_MS) ignores the same physical card being re-read
  over and over while it just sits in front of the reader.
  =====================================================================================
*/
#pragma once             // include this header only once
#include <Arduino.h>      // String, millis(), etc.
#include "config.h"       // SCAN_DEBOUNCE_MS, ADD_CARD_WAIT_TIMEOUT_MS, RESULT_*/ACTION_* strings
#include "clock.h"        // nowMs()
#include "storage.h"      // Student struct, findStudentByUid(), saveStudents(), isStudentBlocked()
#include "logs.h"         // appendLog()
#include "leds.h"         // flashLed()

// ----------------------------- add-student capture state -----------------------------
// This small state machine drives the Settings tab's "Scan New Card" flow. The web
// page calls POST /api/addcard/start, which calls startAddCardWait(); the *next*
// card tapped is then diverted here instead of being treated as an attendance scan.
// The web page polls GET /api/addcard/status until gAddCardCaptured is true, then
// shows the name/phone/group form, using the server-held gAddCardUid as the UID to
// register -- never a UID the browser itself supplies (see web_server.h's
// handlePostStudent() for why that matters).
bool   gAddCardWaiting   = false;   // true while waiting for the next tap to be captured
bool   gAddCardCaptured  = false;   // true once a tap has been captured and is ready for the form
String gAddCardUid       = "";      // the captured card's UID, once gAddCardCaptured is true
unsigned long gAddCardWaitStartedAt = 0;   // millis() when the wait started, for the timeout below

// Begins "waiting for a card" mode -- called when the Settings tab's "Scan New
// Card" button is pressed.
void startAddCardWait() {
  gAddCardWaiting = true;               // start diverting the next card tap
  gAddCardCaptured = false;             // nothing's been captured yet
  gAddCardUid = "";                     // clear any previously captured UID
  gAddCardWaitStartedAt = millis();     // remember when the wait started, for the timeout
}

// Cancels the wait/capture without registering anything -- called if the user
// closes the "waiting for card" dialog, or after a student is successfully
// created (to reset back to a clean idle state).
void cancelAddCardWait() {
  gAddCardWaiting = false;    // stop diverting the next tap
  gAddCardCaptured = false;   // no capture pending
  gAddCardUid = "";           // clear any captured UID
}

// Call regularly (every loop() iteration); flips a stale "waiting" state back off
// after ADD_CARD_WAIT_TIMEOUT_MS so the reader doesn't stay diverted away from
// normal attendance scanning forever if nobody ever taps a card.
void updateAddCardWait() {
  if (gAddCardWaiting && millis() - gAddCardWaitStartedAt > ADD_CARD_WAIT_TIMEOUT_MS) {   // waited too long
    gAddCardWaiting = false;   // give up waiting; back to normal attendance scanning
  }
}

// ----------------------------- scan debounce -----------------------------
// Remembers the last UID read and when, so the SAME physical card held in front
// of the reader for a couple of seconds doesn't get processed as multiple separate
// scans (which would otherwise toggle present/absent back and forth rapidly).
static String gLastScannedUid = "";          // the UID of the most recently processed scan
static unsigned long gLastScannedAtMillis = 0;   // when that scan happened

// ----------------------------- core handler -----------------------------
// The single function called every time rfid.h's pollRfid() reports a card. This is
// the heart of the whole system: it decides whether the tap is a card-registration
// capture, an unknown card, a blocked student, or a normal check-in/check-out, and
// drives the LED + log entry for every one of those outcomes.
void handleCardScan(const String &uid) {
  // Debounce: ignore this exact UID if it was just read a moment ago.
  if (uid == gLastScannedUid && millis() - gLastScannedAtMillis < SCAN_DEBOUNCE_MS) return;   // too soon, same card -- ignore
  gLastScannedUid = uid;              // remember this UID
  gLastScannedAtMillis = millis();    // and when it happened

  // Settings -> Add Student is waiting for a card: capture this UID for
  // registration instead of treating it as an attendance event.
  if (gAddCardWaiting) {
    gAddCardUid = uid;             // remember which card was tapped
    gAddCardWaiting = false;       // no longer waiting -- we got one
    gAddCardCaptured = true;       // ready for the registration form
    flashLed(LED_GREEN);            // visual confirmation the tap registered
    return;   // card-capture, not an attendance event -- nothing logged
  }

  double now = nowMs();
  if (now < 0) now = (double)millis();   // clock not synced yet: fall back to uptime so logs still get a (relative) timestamp

  // Case 1: UID isn't in the roster at all.
  Student *s = findStudentByUid(uid);
  if (!s) {
    appendLog(now, uid, 0, "", "", ACTION_NONE, RESULT_REJECTED_UNKNOWN);   // log it as an unknown-card rejection
    flashLed(LED_RED);                                                       // visual rejection
    return;
  }

  // Case 2: known student, but currently under a block.
  if (isStudentBlocked(*s)) {
    appendLog(now, uid, s->id, s->name, s->group, ACTION_NONE, RESULT_REJECTED_BLOCKED);   // log the blocked attempt
    flashLed(LED_RED);                                                                       // visual rejection
    return;
  }

  // Case 3: known, not blocked -> accept, and toggle their present/absent state.
  // (This is the entire "check in on first tap, check out on the next" behavior.)
  s->present = !s->present;   // flip checked-in/checked-out
  s->lastScanAt = now;         // remember when this happened
  saveStudents();              // persist the updated present/lastScanAt to flash

  const char *action = s->present ? ACTION_CHECKIN : ACTION_CHECKOUT;      // which way did it just flip?
  appendLog(now, uid, s->id, s->name, s->group, action, RESULT_ACCEPTED);   // log the accepted scan
  flashLed(LED_GREEN);                                                       // visual acceptance
}

// ----------------------------- block / unblock -----------------------------
// Places a time-limited block on a student (called from the Block tab, which
// supplies minutes/hours/days as three separate fields that simply add together).
// While blocked, every scan of their card is rejected (see Case 2 above) until
// nowMs() passes s.blockedUntil.
void blockStudent(Student &s, unsigned long minutes, unsigned long hours, unsigned long days) {
  double durationMs = ((double)minutes * 60000.0) + ((double)hours * 3600000.0) + ((double)days * 86400000.0);   // total block length in ms
  double now = nowMs();                                   // the current real time
  if (now < 0) now = (double)millis();                     // fall back to uptime if the clock hasn't synced
  s.blockedAt = now;                                        // remember when the block started
  s.blockedUntil = now + durationMs;                         // and when it should lift
  saveStudents();                                            // persist the block to flash
}

// Lifts a block immediately (the Block tab's "Unblock Now" button), regardless of
// how much time was left on it.
void unblockStudent(Student &s) {
  s.blockedAt = 0;        // no block in place
  s.blockedUntil = 0;     // nothing to expire
  saveStudents();          // persist the lifted block to flash
}
