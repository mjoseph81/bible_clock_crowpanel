# Bible Clock E-Ink (CrowPanel ESP32-S3 4.2")

A standalone Wi-Fi E-Ink Bible Clock built for the **Elecrow CrowPanel ESP32 4.2" E-Paper Display (`PCBA-V1.2A` green-sticker revision)**. Every minute, it synchronizes via NTP and displays a Douay-Rheims Bible (DRB) verse matching the current `Hour:Minute` (or a completely random verse) on a crisp 400×300 1-bit monochrome e-paper canvas.

---

## Features

- **Time-Matched Scripture Lookup:** Maps the current 12-hour clock (`1:01`–`12:59`) to matching `Chapter:Verse` entries stored on an onboard LittleFS partition using a binary offset index (`/index.bin` + `/verses.txt`), with automatic fallback to a random verse from the current hour on `:00` minutes.
- **Random Verse Mode:** Optional toggle in the web portal to pick any verse across the entire Bible every minute.
- **Captive Portal Wi-Fi & Timezone Setup:**
  - Automatically launches a `BibleClock-Setup` Wi-Fi access point (`http://192.168.4.1`) on first boot or if Wi-Fi cannot connect within 15 seconds.
  - Hold the physical **MENU (`IO2`)** button for **3 seconds** at any time to re-enter Setup Mode.
  - Supports asynchronous Wi-Fi network scanning, manual hidden SSID entry, US timezones (`EST/EDT`, `CST/CDT`, `MST/MDT`, `PST/PDT`, `UTC`), and NVS (`Preferences`) persistence.
- **V1.2A Hardware Support:** Configured specifically for the `PCBA-V1.2A` (green circular sticker) hardware revision, driving both power-enable rails (`GPIO 41` and `GPIO 7`) and using the UC8276C/IL0398 LUT refresh driver (`EPD_Display_Fast`).
- **LVGL 1-Bit Framebuffer Pipeline:** Renders typography and layout via LVGL into an 8 KB stripe buffer, packing pixels into a 15 KB MSB-first monochrome buffer with faux-bold scripture reference styling.

---

## Hardware & Pinout (`PCBA-V1.2A` Green-Sticker Revision)

- **Board:** Elecrow CrowPanel ESP32-S3 4.2" E-Paper (`PCBA-V1.2A`, green circular sticker on back)
- **Resolution:** 400 × 300 pixels (1-bit Black/White)

| Signal | ESP32-S3 GPIO | Notes |
| :--- | :---: | :--- |
| **EPD_PWR_1** | `GPIO 7` | Primary display power enable (`HIGH`) |
| **EPD_PWR_2** | `GPIO 41` | Secondary power enable required on `V1.2A` (`HIGH`) |
| **SPI SCK** | `GPIO 12` | Software/Hardware SPI clock |
| **SPI MOSI** | `GPIO 11` | SPI data out |
| **EPD RES** | `GPIO 47` | Hardware reset |
| **EPD DC** | `GPIO 46` | Data/Command select |
| **EPD CS** | `GPIO 45` | Chip select |
| **EPD BUSY** | `GPIO 48` | Busy status input (`0` = idle) |
| **MENU Button** | `GPIO 2` | Active-LOW (`INPUT_PULLUP`); hold 3s for Setup Mode |

---

## Project Structure

```text
bible_clock_eink/
├── bible_clock_crowpanel.ino   # Main firmware (LVGL UI, Wi-Fi/NTP, Captive Portal, LittleFS lookup)
├── EPD.h / EPD.cpp             # V1.2A E-Paper display driver & LUT tables
├── EPD_SPI.h / EPD_SPI.cpp     # Low-level SPI & GPIO definitions for CrowPanel 4.2"
├── partitions.csv              # Custom 8 MB partition table (app + LittleFS/ffat data partition)
├── data/                       # LittleFS filesystem payload (verses.txt & index.bin)
└── README.md
eof
