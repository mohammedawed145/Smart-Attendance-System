/*
  =====================================================================================
   leds.h -- the green ("accepted") / red ("rejected") result LEDs
  =====================================================================================
  Non-blocking on purpose: a flash just records *when* it should turn back off, and
  updateLeds() (called every loop() iteration) checks that -- no delay() anywhere,
  which matters because delay() would freeze RFID polling and the web server too.
  =====================================================================================
*/
#pragma once             // include this header only once
#include <Arduino.h>      // digitalWrite(), pinMode(), millis(), etc.
#include "config.h"       // PIN_LED_GREEN/PIN_LED_RED, LED_ACTIVE_HIGH, LED_FLASH_MS

enum LedColor { LED_NONE, LED_GREEN, LED_RED };   // the three possible LED states

static unsigned long gLedOffAtMillis = 0;   // millis() timestamp when the current flash should end
static LedColor gLedCurrent = LED_NONE;      // which LED (if any) is lit right now

// Turns one LED on/off, accounting for whether the wiring is active-high or
// active-low (see config.h's LED_ACTIVE_HIGH) -- every other function here goes
// through this instead of calling digitalWrite() directly, so that flag only
// needs handling in one place.
static inline void writeLed(int pin, bool on) {
  bool level = LED_ACTIVE_HIGH ? on : !on;      // flip the logic if the wiring is active-low
  digitalWrite(pin, level ? HIGH : LOW);         // actually drive the pin
}

// Called once from setup(): configures both pins as outputs and makes sure
// both LEDs start off.
void initLeds() {
  pinMode(PIN_LED_GREEN, OUTPUT);   // configure the green LED's pin to drive out a signal
  pinMode(PIN_LED_RED, OUTPUT);     // same for the red LED's pin
  writeLed(PIN_LED_GREEN, false);  // make sure green starts off
  writeLed(PIN_LED_RED, false);    // make sure red starts off
}

// Lights the given LED (turning the other one off, in case it was already lit)
// and schedules it to switch off again after LED_FLASH_MS -- called once per
// scan result from attendance.h's handleCardScan().
void flashLed(LedColor color) {
  gLedCurrent = color;                              // remember which color is now lit
  writeLed(PIN_LED_GREEN, color == LED_GREEN);        // on only if green was requested
  writeLed(PIN_LED_RED,   color == LED_RED);          // on only if red was requested
  gLedOffAtMillis = millis() + LED_FLASH_MS;          // schedule the moment it should turn back off
}

// Called every loop() iteration: this is what actually turns a flashing LED back
// off once its time is up. Doing it this way (checking a deadline on every loop
// pass) rather than calling delay(LED_FLASH_MS) keeps the main loop free to keep
// polling the RFID reader and answering web requests while the LED is lit.
void updateLeds() {
  if (gLedCurrent != LED_NONE && millis() >= gLedOffAtMillis) {   // a flash is active and its time is up
    writeLed(PIN_LED_GREEN, false);   // turn green off
    writeLed(PIN_LED_RED, false);     // turn red off
    gLedCurrent = LED_NONE;           // nothing is lit anymore
  }
}
