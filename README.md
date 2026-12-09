# Smart Attendance System

An ESP32 + RFID (MFRC522) attendance kiosk for a lecture hall. A student taps their
card once to check in, taps it again to check out. A green LED means "accepted", a
red LED means "rejected" (an unregistered card, or a card that's currently blocked).
Everything -- the student roster and 30 days of scan history -- is stored on the
ESP32's own flash, and the whole control dashboard is hosted on its own self-contained
Wi-Fi network, no router, no app, and no internet connection needed.

## Files

| File                        | What it does |
|------------------------------|---------------|
| `SmartAttendanceSystem.ino` | Main sketch: boots everything, runs the main loop |
| `config.h`                  | Pin map, Wi-Fi identity, timing, storage file names |
| `clock.h`                   | The device's notion of "real" time, synced from the browser |
| `storage.h`                 | Saves/loads the student roster to flash (LittleFS, as JSON) |
| `logs.h`                    | The append-only scan history (LittleFS, as CSV) + recent/stats caches |
| `rfid.h`                    | MFRC522 polling and UID-to-string conversion |
| `leds.h`                    | The green/red result LEDs (non-blocking) |
| `attendance.h`              | What happens when a card is scanned; block/unblock logic |
| `web_server.h`              | The HTTP + JSON API server |
| `web_pages.h`                | The entire dashboard (HTML/CSS/JS), embedded in flash |

## Wiring

| Component           | ESP32 Pin   | Notes |
|---------------------|-------------|-------|
| MFRC522 SDA         | GPIO 5      | Chip select |
| MFRC522 RST         | GPIO 22     | Reset |
| MFRC522 SCK         | GPIO 18     | Hardware SPI (fixed) |
| MFRC522 MISO        | GPIO 19     | Hardware SPI (fixed) |
| MFRC522 MOSI        | GPIO 23     | Hardware SPI (fixed) |
| MFRC522 3.3V        | 3.3V        | **Not 5V** -- the RC522 board is 3.3V-only |
| MFRC522 GND         | GND         | |
| Green LED (+ resistor) | GPIO 25  | "Accepted" -- recognized card, checked in/out |
| Red LED (+ resistor)   | GPIO 26  | "Rejected" -- unknown card, or currently blocked |

This is a sensible default pin layout for a bare MFRC522 + two LEDs; if your actual
wiring differs, it's a one-line change per pin at the top of `config.h`.

### If the LEDs light up backwards

Flip this flag at the top of `config.h`:
```cpp
#define LED_ACTIVE_HIGH  true   // set to false if your LEDs light when driven LOW
```

## Required libraries

Install these from the Arduino IDE's **Tools → Manage Libraries…**:

- **ArduinoJson** (by Benoit Blanchon) — v7 or newer
- **MFRC522** (by GithubCommunity)

Board: any ESP32 dev board, using the standard **"esp32" by Espressif Systems** boards
package.

**Partition scheme:** under **Tools → Partition Scheme**, pick one with a large
SPIFFS/LittleFS region — e.g. **"No OTA (Large APP)"**. Thirty days of scan history
for a few hundred students adds up to a lot of lines, and the default partition
scheme's flash storage is comparatively small.

LittleFS (used for the roster and logs) is built into the ESP32 core — nothing extra
to install, and nothing to upload separately; it formats itself automatically on first
boot.

## First boot

1. Wire everything per the table above.
2. Open `SmartAttendanceSystem.ino` in the Arduino IDE, select your ESP32 board, port
   and the large-flash partition scheme, then upload.
3. On a phone or laptop, connect to the Wi-Fi network **"Smart Attendance"**, password
   **`Smart123`**.
4. Open a browser to **http://192.168.4.1**.
5. Go to **Settings → Add Student**, press **Scan New Card**, and tap a student's card
   — fill in their name, phone and academic group, and save.

## How a scan is handled

- **Unknown card** → rejected, red LED, logged as "rejected — unknown card".
- **Known card, currently blocked** → rejected, red LED, logged as "rejected — blocked".
- **Known card, not blocked** → accepted, green LED. Toggles between check-in and
  check-out each time: first tap of the day checks the student in, the next tap checks
  them out, and so on.

A card held in front of the reader won't double-trigger — the same UID is ignored for
a couple of seconds after its last read.

## Block / Unblock

From the **Block** tab, search for a student and set a duration in minutes, hours
and/or days (they combine — e.g. 1 day + 2 hours). While blocked, any scan of their
card is rejected (red LED) and logged, and the Block tab shows a live countdown.
**Unblock Now** lifts it immediately.

## Real time, without an RTC or internet

This Access Point has no internet (so no NTP) and no RTC chip. The only source of real
date/time it has is whichever device opens the dashboard: the web page reads its own
clock once on load (and again every 5 minutes) and sends it to the ESP32, which
remembers the offset from its own uptime counter. This is what the block countdown,
"today"/"last 7 days" stats, and every log timestamp are based on.

Practically, this means:
- Open the dashboard on any phone/laptop at least once after a power cycle, and
  everything will have correct real timestamps and correctly-expiring blocks from
  that point on.
- If a reboot happens and *nobody* has opened the dashboard yet, any student who was
  blocked before the reboot is treated as **still blocked** (rather than risk a block
  silently expiring early) until the clock re-syncs.
- Want this to be fully automatic and survive power loss without a browser? Wire up a
  DS3231 RTC module (I²C) and swap `clock.h`'s sync source for it — everything else
  (logs, blocks, stats) already works in terms of a single `nowMs()` function, so that
  swap is contained to one file.

## Data storage & retention

- **Roster** (`/students.json`) — every registered student: card UID, name, phone,
  group, current present/absent state, and block status. Rewritten whenever it
  changes.
- **Scan history** (`/logs.csv`) — one line per scan, appended as it happens (nothing
  is ever rewritten just to add a line). Automatically trimmed to the last **30 days**
  every few hours, once the clock has synced.
- **Settings → Clear All Logs** wipes the scan history immediately and permanently, if
  you need the flash space back sooner or want a clean slate.
- Removing a student (from the **Individual** tab) deletes their roster entry and card
  registration, but their past scans stay visible in the **Logs** tab — their name and
  group are copied into each log line at the moment of the scan, not looked up later.

## The website

Five tabs, everything served directly from the ESP32 — no internet required:

- **Dashboard** — student counts, today's accepted/rejected scans, a 7-day attendance
  chart, and the last 10 scans.
- **Settings** — add a student (tap their card, then fill in their details), see
  storage usage, clear all logs, and view the network/device info.
- **Block** — search a student and place or lift a time-limited block.
- **Logs** — the full, searchable and filterable scan history for the last 30 days.
- **Individual** — look up one student by name or card ID and see their complete
  personal history (check-ins, check-outs, and any rejected attempts).

## Astro Point 2026
