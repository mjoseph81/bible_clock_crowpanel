#include <WiFi.h>
#include <Wire.h>
#include <LittleFS.h>
#include <FFat.h>
#include <time.h>
#include <TCA9554.h>
#include <lvgl.h>
#include <Arduino_GFX_Library.h>
#include "secrets.h"



#ifndef BLACK
  #define BLACK   RGB565_BLACK
  #define WHITE   RGB565_WHITE
  #define RED     RGB565_RED
  #define GREEN   RGB565_GREEN
  #define BLUE    RGB565_BLUE
  #define CYAN    RGB565_CYAN
  #define MAGENTA RGB565_MAGENTA
  #define YELLOW  RGB565_YELLOW
#endif

// ================= USER CONFIG =================
const char* WIFI_SSID     = SECRET_WIFI_SSID;
const char* WIFI_PASSWORD = SECRET_WIFI_PASSWORD;
// POSIX timezone string for US Eastern Time (handles EST/EDT automatically)
const char* TZ_INFO       = "EST5EDT,M3.2.0,M11.1.0";
const char* NTP_SERVER    = "pool.ntp.org";

// ================= WAVESHARE 3.5" PINOUT =================
#define LCD_DC    27
#define LCD_CS    5
#define LCD_SCK   18
#define LCD_MOSI  23
#define LCD_MISO  19
#define LCD_BL    25
#define I2C_SDA   21
#define I2C_SCL   22
#define TCA_ADDR  0x20

// ================= DISPLAY & LVGL GLOBALS =================
TCA9554 TCA(TCA_ADDR);
Arduino_DataBus *bus = new Arduino_ESP32SPI(LCD_DC, LCD_CS, LCD_SCK, LCD_MOSI, LCD_MISO);
// Rotation 1 = Landscape (480 x 320)
Arduino_GFX *gfx = new Arduino_ST7796(bus, GFX_NOT_DEFINED, 1 /* rotation */, true /* IPS */);

static const uint32_t SCREEN_W = 480;
static const uint32_t SCREEN_H = 320;
static lv_disp_draw_buf_t draw_buf;
static lv_color_t buf1[SCREEN_W * 4];

// UI Elements
lv_obj_t *label_time;
lv_obj_t *label_verse;
lv_obj_t *label_ref;

int last_displayed_minute = -1;

// ================= LVGL FLUSH CALLBACK =================
void my_disp_flush(lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *color_p) {
  uint32_t w = (area->x2 - area->x1 + 1);
  uint32_t h = (area->y2 - area->y1 + 1);
  gfx->draw16bitRGBBitmap(area->x1, area->y1, (uint16_t *)&color_p->full, w, h);
  lv_disp_flush_ready(disp);
}

// ================= VERSE LOOKUP FROM LITTLEFS =================
bool getRandomVerseForTime(int hour12, int minute, String &outRef, String &outText) {
  if (hour12 < 1 || hour12 > 12 || minute < 0 || minute >= 60) {
    return false;
  }

  File idxFile = LittleFS.open("/index.bin", "r");
  if (!idxFile) {
    outRef = "FS Error";
    outText = "Could not open /index.bin";
    return false;
  }

  uint32_t offset = 0;
  uint16_t count = 0;

  if (minute == 0) {
    // At :00, read all 60 slots (360 bytes) for chapter `hour12` and pick a random valid verse (1..59)
    uint32_t offsets[60];
    uint16_t counts[60];
    int validMins[60];
    int validTotal = 0;

    int baseSlot = (hour12 - 1) * 60;
    idxFile.seek(baseSlot * 6);
    for (int m = 0; m < 60; m++) {
      idxFile.read((uint8_t*)&offsets[m], 4);
      idxFile.read((uint8_t*)&counts[m], 2);
      if (m >= 1 && counts[m] > 0) {
        validMins[validTotal++] = m;
      }
    }

    if (validTotal > 0) {
      int chosenMin = validMins[random(0, validTotal)];
      offset = offsets[chosenMin];
      count  = counts[chosenMin];
    }
  } else {
    // Standard lookup for :01 through :59
    int slot = (hour12 - 1) * 60 + minute;
    idxFile.seek(slot * 6);
    idxFile.read((uint8_t*)&offset, 4);
    idxFile.read((uint8_t*)&count, 2);
  }

  idxFile.close();

  if (count == 0) {
    outRef = "";
    outText = "No matching verse for this minute.";
    return false;
  }

  // Pick a random book among all matches for that chapter:verse
  uint16_t pick = random(0, count);

  File verseFile = LittleFS.open("/verses.txt", "r");
  if (!verseFile) return false;

  verseFile.seek(offset);
  String line;
  for (uint16_t i = 0; i <= pick; i++) {
    line = verseFile.readStringUntil('\n');
  }
  verseFile.close();

  line.trim();
  int sep = line.indexOf('|');
  if (sep > 0) {
    outRef  = line.substring(0, sep);
    outText = line.substring(sep + 1);
    return true;
  }
  return false;
}

// ================= BUILD UI (400x300 TARGET BOX) =================
void buildUI() {
  lv_obj_set_style_bg_color(lv_scr_act(), lv_color_hex(0x222222), 0);

  lv_obj_t *paper = lv_obj_create(lv_scr_act());
  lv_obj_set_size(paper, 400, 300);
  lv_obj_center(paper);
  lv_obj_set_style_bg_color(paper, lv_color_white(), 0);
  lv_obj_set_style_border_color(paper, lv_color_black(), 0);
  lv_obj_set_style_border_width(paper, 2, 0);
  lv_obj_set_style_radius(paper, 0, 0);
  lv_obj_set_style_pad_all(paper, 14, 0);
  lv_obj_clear_flag(paper, LV_OBJ_FLAG_SCROLLABLE);

  // 1. Top Center: Current Time
  label_time = lv_label_create(paper);
  lv_label_set_text(label_time, "--:--");
  lv_obj_set_style_text_color(label_time, lv_color_black(), 0);
  lv_obj_set_style_text_font(label_time, &lv_font_montserrat_28, 0);
  lv_obj_align(label_time, LV_ALIGN_TOP_MID, 0, 0);

  // Horizontal divider under the clock
  lv_obj_t *line = lv_obj_create(paper);
  lv_obj_set_size(line, 340, 2);
  lv_obj_set_style_bg_color(line, lv_color_black(), 0);
  lv_obj_set_style_border_width(line, 0, 0);
  lv_obj_align(line, LV_ALIGN_TOP_MID, 0, 38);

  // 2. Bottom Center: Scripture Reference
  label_ref = lv_label_create(paper);
  lv_label_set_text(label_ref, "Syncing NTP...");
  lv_obj_set_style_text_color(label_ref, lv_color_black(), 0);
  lv_obj_set_style_text_font(label_ref, &lv_font_montserrat_16, 0);
  lv_obj_align(label_ref, LV_ALIGN_BOTTOM_MID, 0, 0);

  // 3. Center Justified: Bible Verse
  label_verse = lv_label_create(paper);
  lv_label_set_long_mode(label_verse, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(label_verse, 368);
  lv_obj_set_style_text_align(label_verse, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_color(label_verse, lv_color_black(), 0);
  lv_obj_set_style_text_font(label_verse, &lv_font_montserrat_20, 0);
  lv_label_set_text(label_verse, "Connecting to Wi-Fi and fetching time...");
  lv_obj_align(label_verse, LV_ALIGN_CENTER, 0, 8);
}

// ================= UPDATE SCREEN ON NEW MINUTE =================
void updateClockAndVerse() {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo, 100)) {
    return;
  }

  if (timeinfo.tm_min == last_displayed_minute) {
    return;
  }
  last_displayed_minute = timeinfo.tm_min;

  int hour12 = timeinfo.tm_hour % 12;
  if (hour12 == 0) hour12 = 12;
  const char* ampm = (timeinfo.tm_hour >= 12) ? "PM" : "AM";

  char timeStr[16];
  snprintf(timeStr, sizeof(timeStr), "%d:%02d %s", hour12, timeinfo.tm_min, ampm);
  lv_label_set_text(label_time, timeStr);

  String ref, verseText;
  getRandomVerseForTime(hour12, timeinfo.tm_min, ref, verseText);

  if (verseText.length() > 260) {
    lv_obj_set_style_text_font(label_verse, &lv_font_montserrat_16, 0);
  } else {
    lv_obj_set_style_text_font(label_verse, &lv_font_montserrat_20, 0);
  }

  lv_label_set_text(label_verse, verseText.c_str());
  lv_label_set_text(label_ref, (ref).c_str());
}

// ================= SETUP & LOOP =================
void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n[1] Booted into setup");

  // 1. Start Wi-Fi in background while LCD initializes
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  // 2. Initialize I2C & TCA9554 I/O Expander
  Serial.println("[2] Starting I2C / Expander");
  Wire.begin(I2C_SDA, I2C_SCL, 100000);
  if (TCA.begin()) {
    TCA.pinMode1(0, OUTPUT); // LCD Power
    TCA.pinMode1(1, OUTPUT); // LCD Reset
    TCA.pinMode1(2, OUTPUT); // Touch Reset/Enable
  }

  // 3. Initialize Display & Backlight PWM
  Serial.println("[3] Starting GFX");
  gfx->begin();
  gfx->fillScreen(BLACK);
  ledcAttach(LCD_BL, 5000, 8);
  ledcWrite(LCD_BL, 255);

  // 4. Initialize LVGL with static 4-line buffer
  Serial.println("[4] Starting LVGL");
  lv_init();
  lv_disp_draw_buf_init(&draw_buf, buf1, NULL, SCREEN_W * 4);

  static lv_disp_drv_t disp_drv;
  lv_disp_drv_init(&disp_drv);
  disp_drv.hor_res = SCREEN_W;
  disp_drv.ver_res = SCREEN_H;
  disp_drv.flush_cb = my_disp_flush;
  disp_drv.draw_buf = &draw_buf;
  lv_disp_drv_register(&disp_drv);

  buildUI();
  lv_tick_inc(5);
  lv_timer_handler();

  // 5. Mount LittleFS on the 9MB ffat partition
  Serial.println("[5] Mounting LittleFS");
  if (!LittleFS.begin(true, "/littlefs", 10, "ffat")) {
    Serial.println("[!] LittleFS Mount Failed!");
    lv_label_set_text(label_verse, "LittleFS Mount Failed!");
    lv_tick_inc(5);
    lv_timer_handler();
    while (1) delay(1000);
  }

  // 6. Wait for Wi-Fi & Sync NTP
  Serial.println("[6] Setting up Wifi and NTP");
  while (WiFi.status() != WL_CONNECTED) {
    lv_tick_inc(50);
    lv_timer_handler();
    delay(50);
  }

  configTzTime(TZ_INFO, NTP_SERVER);
  randomSeed(esp_random());

  struct tm timeinfo;
  while (!getLocalTime(&timeinfo, 500)) {
    lv_tick_inc(50);
    lv_timer_handler();
  }

  Serial.println("[7] Calling updateClockAndVerse()");
  updateClockAndVerse();
  lv_tick_inc(5);
  lv_timer_handler();

  Serial.println("[8] Setup complete");
}

void loop() {
  lv_tick_inc(5);
  lv_timer_handler();
  updateClockAndVerse();
  delay(5);
}