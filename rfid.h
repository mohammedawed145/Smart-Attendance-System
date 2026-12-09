/*
  =====================================================================================
   rfid.h -- MFRC522 reader: polling for a card and turning its UID into a string
  =====================================================================================
  Requires the "MFRC522" library (by GithubCommunity) -- install from the Arduino IDE's
  Tools -> Manage Libraries.

  Wiring (see config.h to change pins):
    SDA/SS -> PIN_RFID_SS     RST -> PIN_RFID_RST
    SCK  -> GPIO18 (hardware SPI, fixed)
    MISO -> GPIO19 (hardware SPI, fixed)
    MOSI -> GPIO23 (hardware SPI, fixed)
    3.3V -> 3.3V (NOT 5V -- the RC522 board is 3.3V-only)   GND -> GND
  =====================================================================================
*/
#pragma once             // include this header only once
#include <Arduino.h>      // String, byte, etc.
#include <SPI.h>          // the hardware SPI bus the MFRC522 talks over
#include <MFRC522.h>      // the reader library itself
#include "config.h"       // PIN_RFID_SS / PIN_RFID_RST

// The MFRC522 library object representing the physical reader. SCK/MISO/MOSI are
// wired to the ESP32's fixed hardware SPI pins (set up by SPI.begin() below); SS and
// RST are the two configurable pins, taken from config.h.
MFRC522 mfrc522(PIN_RFID_SS, PIN_RFID_RST);

// Starts the SPI bus and brings the reader chip up. Called once from setup().
void initRfid() {
  SPI.begin();          // bring up the SPI bus on its fixed hardware pins (18/19/23)
  mfrc522.PCD_Init();   // initialize the reader chip itself over that bus
}
// 21 73 A6 8H

// A card's UID is a handful of raw bytes (e.g. 0x04 0xA3 0xF2 0xC1) -- this turns
// that into the uppercase hex string ("04A3F2C1") used everywhere else in the
// firmware (student.uid, log lines, the JSON API) since strings are far easier to
// store/compare/display than raw byte arrays.
static String uidToString(MFRC522::Uid &uid) {
  String s;                           // the string being built up
  s.reserve(uid.size * 2);             // each byte becomes 2 hex characters -- pre-size for that
  for (byte i = 0; i < uid.size; i++) {   // walk every byte of the UID (typically 4 or 7 bytes)
    if (uid.uidByte[i] < 0x10) s += '0';   // pad single hex digits ("A" -> "0A") so every byte is exactly 2 chars
    s += String(uid.uidByte[i], HEX);       // append this byte's hex digits
  }
  s.toUpperCase();                     // "04a3f2c1" -> "04A3F2C1", the convention used everywhere else
  return s;                            // the finished UID string
}

// Called every loop() iteration to check for a card. Returns true (and fills
// uidOut with its UID string) exactly once per card presentation -- PICC_HaltA()
// and PCD_StopCrypto1() put the card back to sleep so the *same* physical tap
// doesn't get read over and over while it's held in front of the reader (though
// attendance.h's own debounce timer is the main defense against that).
bool pollRfid(String &uidOut) {
  if (!mfrc522.PICC_IsNewCardPresent()) return false;   // nothing in range right now
  if (!mfrc522.PICC_ReadCardSerial()) return false;      // something's there, but the read failed
  uidOut = uidToString(mfrc522.uid);   // convert the raw bytes the library just read into our hex string
  mfrc522.PICC_HaltA();                 // tell the card to stop responding for now
  mfrc522.PCD_StopCrypto1();            // turn off any crypto session the read may have started
  return true;                          // a card was successfully read this call
}
