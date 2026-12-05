================================================================================
ESP32 BIBLE CLOCK (DOUAY-RHEIMS BIBLE)
================================================================================

OVERVIEW
--------
An offline-capable, NTP-synchronized ESP32 Bible Clock that displays Scripture
verses from the Douay-Rheims Bible (DRB), updating every minute.

Verse text and binary lookup tables are stored directly in onboard flash via
LittleFS—requiring no external web APIs once time is synced over NTP. The UI
and input handling are built around a clean 400x300 layout and a single
physical GPIO button so the firmware can transition smoothly from the current
3.5" ST7796 LCD prototype to a low-power E-Ink display.


KEY FEATURES
------------
1. Dual Verse Selection Modes:
   - Match Clock Time (Chapter:Verse): Maps the current 12-hour clock time
     (H:MM) to a matching Chapter:Verse across the Bible (e.g., 3:16 displays
     a random book's 3:16). At the top of each hour (:00), it automatically
     scans all valid verses (1..59) in that chapter and picks one at random.
   - Completely Random Verse: Selects any verse at random across the entire
     indexed Douay-Rheims dataset on every minute change.

2. Captive-Portal Wi-Fi & Device Configuration:
   - Automatically enters Setup Mode on first boot (when no SSID is saved) or
     if Wi-Fi fails to connect within 15 seconds.
   - Can be triggered manually anytime by holding the onboard BOOT button
     (GPIO 0) for 3 seconds.
   - Broadcasts an open SoftAP ("BibleClock-Setup" at http://192.168.4.1)
     with automatic DNS captive-portal redirection.
   - Scans and populates a dropdown of nearby Wi-Fi networks with signal
     strength (dBm), includes a manual SSID entry option for hidden networks,
     a "Show password" toggle, POSIX timezone selection (US Eastern, Central,
     Mountain, Pacific, and UTC), and Verse Selection Mode.

3. Persistent Non-Volatile Storage (NVS):
   - Saves Wi-Fi SSID, password, timezone, and verse mode using ESP32
     Preferences so settings survive power cycles and firmware uploads.

4. Fast Flash-Backed Scripture Lookup:
   - Uses a custom Python builder (getBible.py) to parse the Douay-Rheims
     text into verses.txt and a 720-slot binary offset/count table (index.bin)
     stored on a LittleFS partition.
   - Automatically scales font size (Montserrat 20pt vs. 16pt) based on verse
     length to prevent text clipping.


HARDWARE & PINOUT (CURRENT LCD PROTOTYPE)
-----------------------------------------
- MCU: ESP32 with 16MB Flash (Tools -> Flash Size: "16MB (128Mb)")
- Display: 3.5" ST7796 SPI IPS LCD (480x320 landscape, 400x300 UI frame)
  - LCD_DC:   GPIO 27
  - LCD_CS:   GPIO 5
  - LCD_SCK:  GPIO 18
  - LCD_MOSI: GPIO 23
  - LCD_MISO: GPIO 19
  - LCD_BL:   GPIO 25 (5kHz LEDC PWM)
- I/O Expander: TCA9554 @ 0x20 (SDA: GPIO 21, SCL: GPIO 22)
- Config Trigger: Integrated BOOT button on GPIO 0 (active LOW, internal pull-up;
  RTC-capable for future ESP_SLEEP_WAKEUP_EXT0 deep-sleep wake on E-Ink)


REPOSITORY FILES
----------------
- bible_clock.ino : Main ESP32 Arduino firmware (LVGL UI, LittleFS lookup,
                    NTP time sync, NVS Preferences, and captive portal).
- partitions.csv  : Custom 16MB partition table allocating 6MB to app0
                    (0x10000) and ~9.8MB to LittleFS/ffat (0x610000).
- getBible.py     : Python script that parses Douay-Rheims source text into
                    data/verses.txt and data/index.bin.
- data/verses.txt : Formatted Scripture lines ("Book Chapter:Verse|Text").
- data/index.bin  : Binary index of 720 (hour12, minute) slots (offset + count).
- flashBible.txt  : Instructions for building and flashing the LittleFS image.
- readme.txt      : Project documentation.


FIRST-TIME SETUP & USAGE
------------------------
1. Ensure Arduino IDE has Tools -> Flash Size set to "16MB (128Mb)" so the
   custom partitions.csv loads properly.
2. Flash the LittleFS data image (see flashBible.txt) and upload
   bible_clock.ino.
3. On first boot, connect a phone or computer to the "BibleClock-Setup"
   Wi-Fi network and open http://192.168.4.1 (if the portal does not pop up
   automatically).
4. Choose your Wi-Fi network, enter the password, select your Timezone and
   Verse Selection Mode, and click "Save & Reboot".
5. To change settings later, press and hold the BOOT button for 3 seconds.
================================================================================
