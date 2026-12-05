#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <Preferences.h>
#include <Wire.h>
#include <LittleFS.h>
#include <time.h>
#include <TCA9554.h>
#include <lvgl.h>
#include <Arduino_GFX_Library.h>

// ================= HARDWARE & PINOUT =================
#define LCD_DC      27
#define LCD_CS      5
#define LCD_SCK     18
#define LCD_MOSI    23
#define LCD_MISO    19
#define LCD_BL      25
#define I2C_SDA     21
#define I2C_SCL     22
#define TCA_ADDR    0x20
#define CONFIG_BTN  0     // Integrated BOOT button (active LOW)

#ifndef BLACK
  #define BLACK   RGB565_BLACK
#endif

// ================= CONFIG & NVS GLOBALS =================
Preferences prefs;
WebServer server(80);
DNSServer dnsServer;

const char* AP_SSID        = "BibleClock-Setup";
const char* NTP_SERVER     = "pool.ntp.org";
const char* DEFAULT_TZ     = "EST5EDT,M3.2.0,M11.1.0";

String cfg_ssid = "";
String cfg_pass = "";
String cfg_tz   = DEFAULT_TZ;
String cfg_mode = "time";   // "time" = match clock time, "random" = any random verse
String scannedSsidOptions = "";

// ================= DISPLAY & LVGL GLOBALS =================
TCA9554 TCA(TCA_ADDR);
Arduino_DataBus *bus = new Arduino_ESP32SPI(LCD_DC, LCD_CS, LCD_SCK, LCD_MOSI, LCD_MISO);
Arduino_GFX *gfx = new Arduino_ST7796(bus, GFX_NOT_DEFINED, 1, true);

static const uint32_t SCREEN_W = 480;
static const uint32_t SCREEN_H = 320;
static lv_disp_draw_buf_t draw_buf;
static lv_color_t buf1[SCREEN_W * 4];

lv_obj_t *label_time;
lv_obj_t *label_verse;
lv_obj_t *label_ref;

int last_displayed_minute = -1;
unsigned long holdStartMs = 0;

// ================= LVGL FLUSH CALLBACK =================
void my_disp_flush(lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *color_p) {
  uint32_t w = (area->x2 - area->x1 + 1);
  uint32_t h = (area->y2 - area->y1 + 1);
  gfx->draw16bitRGBBitmap(area->x1, area->y1, (uint16_t *)&color_p->full, w, h);
  lv_disp_flush_ready(disp);
}

// ================= BUTTON TRIGGER CHECK =================
bool isConfigTriggerHeld() {
  return (digitalRead(CONFIG_BTN) == LOW);
}

// ================= WIFI SCAN & CAPTIVE PORTAL =================
void scanAvailableNetworks() {
  WiFi.disconnect(true);
  delay(100);
  WiFi.mode(WIFI_STA);
  delay(100);

  int n = WiFi.scanNetworks();
  scannedSsidOptions = "";

  String seen[32];
  int seenCount = 0;

  for (int i = 0; i < n && seenCount < 32; i++) {
    String ssid = WiFi.SSID(i);
    if (ssid.length() == 0) continue;

    bool duplicate = false;
    for (int j = 0; j < seenCount; j++) {
      if (seen[j] == ssid) {
        duplicate = true;
        break;
      }
    }
    if (duplicate) continue;
    seen[seenCount++] = ssid;

    String selected = (ssid == cfg_ssid) ? " selected" : "";
    int rssi = WiFi.RSSI(i);
    scannedSsidOptions += "<option value=\"" + ssid + "\"" + selected + ">" +
                          ssid + " (" + String(rssi) + " dBm)</option>\n";
  }

  WiFi.scanDelete();
}

String buildConfigHtml() {
  String html = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>Bible Clock Setup</title>
  <style>
    body { font-family: -apple-system, sans-serif; background: #1e293b; color: #f8fafc; padding: 20px; }
    .card { max-width: 400px; margin: 0 auto; background: #0f172a; padding: 24px; border-radius: 10px; box-shadow: 0 4px 12px rgba(0,0,0,0.4); }
    h2 { margin-top: 0; text-align: center; }
    label { display: block; margin-top: 14px; font-size: 14px; color: #94a3b8; }
    input[type="text"], input[type="password"], select { width: 100%; padding: 10px; margin-top: 6px; border-radius: 6px; border: 1px solid #334155; background: #1e293b; color: #fff; box-sizing: border-box; font-size: 16px; }
    .show-pass { display: flex; align-items: center; gap: 8px; margin-top: 8px; font-size: 14px; color: #cbd5e1; cursor: pointer; }
    .show-pass input { width: auto; margin: 0; }
    .row { display: flex; gap: 8px; align-items: center; margin-top: 6px; }
    .row select { margin-top: 0; flex: 1; }
    .rescan { width: auto; margin-top: 0; padding: 10px 14px; background: #334155; font-size: 14px; }
    .rescan:hover { background: #475569; }
    button { width: 100%; margin-top: 22px; padding: 12px; background: #2563eb; color: #fff; border: none; border-radius: 6px; font-size: 16px; font-weight: bold; cursor: pointer; }
    button:hover { background: #1d4ed8; }
  </style>
</head>
<body>
  <div class="card">
    <h2>Bible Clock Setup</h2>
    <form action="/save" method="POST">
      <label>Wi-Fi Network (SSID)</label>
      <div class="row">
        <select id="ssid_select" name="ssid_select" onchange="toggleManualSsid()">
)rawliteral";

  html += scannedSsidOptions;
  html += R"rawliteral(
          <option value="__manual__">Other (Enter manually)...</option>
        </select>
        <button type="button" class="rescan" onclick="location.href='/rescan'">Scan</button>
      </div>

      <input type="text" id="ssid_manual" name="ssid_manual" value=")rawliteral";
  html += cfg_ssid;
  html += R"rawliteral(" placeholder="Enter hidden SSID" style="display:none; margin-top:8px;">

      <label>Wi-Fi Password</label>
      <input type="password" id="pass" name="pass" value=")rawliteral";
  html += cfg_pass;
  html += R"rawliteral(" placeholder="Enter Wi-Fi Password">
      <label class="show-pass">
        <input type="checkbox" onclick="var p=document.getElementById('pass'); p.type=this.checked?'text':'password';">
        Show password
      </label>

      <label>Timezone</label>
      <select name="tz">
        <option value="EST5EDT,M3.2.0,M11.1.0")rawliteral";
  if (cfg_tz == "EST5EDT,M3.2.0,M11.1.0") html += " selected";
  html += R"rawliteral(>US Eastern (EST/EDT)</option>
        <option value="CST6CDT,M3.2.0,M11.1.0")rawliteral";
  if (cfg_tz == "CST6CDT,M3.2.0,M11.1.0") html += " selected";
  html += R"rawliteral(>US Central (CST/CDT)</option>
        <option value="MST7MDT,M3.2.0,M11.1.0")rawliteral";
  if (cfg_tz == "MST7MDT,M3.2.0,M11.1.0") html += " selected";
  html += R"rawliteral(>US Mountain (MST/MDT)</option>
        <option value="PST8PDT,M3.2.0,M11.1.0")rawliteral";
  if (cfg_tz == "PST8PDT,M3.2.0,M11.1.0") html += " selected";
  html += R"rawliteral(>US Pacific (PST/PDT)</option>
        <option value="UTC0")rawliteral";
  if (cfg_tz == "UTC0") html += " selected";
  html += R"rawliteral(>UTC</option>
      </select>

      <label>Verse Selection Mode</label>
      <select name="mode">
        <option value="time")rawliteral";
  if (cfg_mode == "time") html += " selected";
  html += R"rawliteral(>Match Clock Time (Chapter:Verse)</option>
        <option value="random")rawliteral";
  if (cfg_mode == "random") html += " selected";
  html += R"rawliteral(>Completely Random Verse</option>
      </select>

      <button type="submit">Save &amp; Reboot</button>
    </form>
  </div>
  <script>
    function toggleManualSsid() {
      var sel = document.getElementById('ssid_select');
      var manual = document.getElementById('ssid_manual');
      manual.style.display = (sel.value === '__manual__') ? 'block' : 'none';
      manual.required = (sel.value === '__manual__');
    }
    toggleManualSsid();
  </script>
</body>
</html>
)rawliteral";
  return html;
}

void handleRoot() {
  server.send(200, "text/html", buildConfigHtml());
}

void handleSave() {
  String newSsid = server.arg("ssid_select");
  if (newSsid == "__manual__") {
    newSsid = server.arg("ssid_manual");
  }
  newSsid.trim();

  if (newSsid.length() > 0) {
    String newPass = server.arg("pass");
    String newTz   = server.arg("tz");
    String newMode = server.arg("mode");

    prefs.begin("bible_clock", false);
    prefs.putString("ssid", newSsid);
    prefs.putString("pass", newPass);
    if (newTz.length() > 0) {
      prefs.putString("tz", newTz);
    }
    if (newMode == "random" || newMode == "time") {
      prefs.putString("mode", newMode);
    }
    prefs.end();

    server.send(200, "text/html",
      "<html><body style='font-family:sans-serif;background:#0f172a;color:#fff;text-align:center;padding:40px;'>"
      "<h2>Settings Saved!</h2><p>Rebooting Bible Clock...</p></body></html>");

    lv_label_set_text(label_verse, "Settings saved!\nRebooting...");
    lv_tick_inc(5);
    lv_timer_handler();
    delay(1500);
    ESP.restart();
  } else {
    server.send(400, "text/plain", "Missing SSID");
  }
}

void enterConfigMode() {
  Serial.println("[CFG] Scanning Wi-Fi networks...");
  lv_label_set_text(label_time, "SETUP MODE");
  lv_obj_set_style_text_font(label_verse, &lv_font_montserrat_16, 0);
  lv_label_set_text(label_verse, "Scanning nearby Wi-Fi networks...");
  lv_label_set_text(label_ref, "Please wait...");
  lv_tick_inc(5);
  lv_timer_handler();

  scanAvailableNetworks();

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID);

  IPAddress apIP = WiFi.softAPIP();
  Serial.print("[CFG] AP IP: ");
  Serial.println(apIP);

  String msg = "1. Connect phone/PC to Wi-Fi:\n" + String(AP_SSID) +
               "\n\n2. Open browser to:\nhttp://" + apIP.toString();
  lv_label_set_text(label_verse, msg.c_str());
  lv_label_set_text(label_ref, "Waiting for configuration...");
  lv_tick_inc(5);
  lv_timer_handler();

  dnsServer.start(53, "*", apIP);

  server.on("/", HTTP_GET, handleRoot);
  server.on("/rescan", HTTP_GET, []() {
    WiFi.softAPdisconnect(true);
    scanAvailableNetworks();
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID);
    server.sendHeader("Location", "/");
    server.send(302, "text/plain", "");
  });
  server.on("/save", HTTP_POST, handleSave);
  server.onNotFound(handleRoot);
  server.begin();

  while (true) {
    dnsServer.processNextRequest();
    server.handleClient();
    lv_tick_inc(5);
    lv_timer_handler();
    delay(5);
  }
}

// ================= VERSE LOOKUP FROM LITTLEFS =================
bool getCompletelyRandomVerse(String &outRef, String &outText) {
  File verseFile = LittleFS.open("/verses.txt", "r");
  if (!verseFile) {
    outRef = "FS Error";
    outText = "Could not open /verses.txt";
    return false;
  }

  size_t fileSize = verseFile.size();
  if (fileSize == 0) {
    verseFile.close();
    return false;
  }

  // Seek to a random byte offset, skip the partial line, and read the next full line
  uint32_t randPos = random(0, fileSize);
  verseFile.seek(randPos);
  if (randPos > 0) {
    verseFile.readStringUntil('\n');
  }

  String line = verseFile.readStringUntil('\n');
  line.trim();

  // Wrap around to the start of the file if randPos landed on the final line
  if (line.length() == 0) {
    verseFile.seek(0);
    line = verseFile.readStringUntil('\n');
    line.trim();
  }
  verseFile.close();

  int sep = line.indexOf('|');
  if (sep > 0) {
    outRef  = line.substring(0, sep);
    outText = line.substring(sep + 1);
    return true;
  }
  return false;
}

bool getRandomVerseForTime(int hour12, int minute, String &outRef, String &outText) {
  if (cfg_mode == "random") {
    return getCompletelyRandomVerse(outRef, outText);
  }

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

  label_time = lv_label_create(paper);
  lv_label_set_text(label_time, "--:--");
  lv_obj_set_style_text_color(label_time, lv_color_black(), 0);
  lv_obj_set_style_text_font(label_time, &lv_font_montserrat_28, 0);
  lv_obj_align(label_time, LV_ALIGN_TOP_MID, 0, 0);

  lv_obj_t *line = lv_obj_create(paper);
  lv_obj_set_size(line, 340, 2);
  lv_obj_set_style_bg_color(line, lv_color_black(), 0);
  lv_obj_set_style_border_width(line, 0, 0);
  lv_obj_align(line, LV_ALIGN_TOP_MID, 0, 38);

  label_ref = lv_label_create(paper);
  lv_label_set_text(label_ref, "Hold BOOT 3s for Setup");
  lv_obj_set_style_text_color(label_ref, lv_color_black(), 0);
  lv_obj_set_style_text_font(label_ref, &lv_font_montserrat_16, 0);
  lv_obj_align(label_ref, LV_ALIGN_BOTTOM_MID, 0, 0);

  label_verse = lv_label_create(paper);
  lv_label_set_long_mode(label_verse, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(label_verse, 368);
  lv_obj_set_style_text_align(label_verse, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_color(label_verse, lv_color_black(), 0);
  lv_obj_set_style_text_font(label_verse, &lv_font_montserrat_20, 0);
  lv_label_set_text(label_verse, "Connecting to Wi-Fi...");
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
  delay(500);
  pinMode(CONFIG_BTN, INPUT_PULLUP);

  // 1. Load saved settings from NVS (Preferences)
  prefs.begin("bible_clock", true);
  cfg_ssid = prefs.getString("ssid", "");
  cfg_pass = prefs.getString("pass", "");
  cfg_tz   = prefs.getString("tz", DEFAULT_TZ);
  cfg_mode = prefs.getString("mode", "time");
  prefs.end();

  // 2. Initialize I2C & TCA9554
  Wire.begin(I2C_SDA, I2C_SCL, 100000);
  if (TCA.begin()) {
    TCA.pinMode1(0, OUTPUT);
    TCA.pinMode1(1, OUTPUT);
    TCA.pinMode1(2, OUTPUT);
  }

  // 3. Initialize Display & Backlight PWM
  gfx->begin();
  gfx->fillScreen(BLACK);
  ledcAttach(LCD_BL, 5000, 8);
  ledcWrite(LCD_BL, 255);

  // 4. Initialize LVGL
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

  // 5. Mount LittleFS
  if (!LittleFS.begin(true, "/littlefs", 10, "ffat")) {
    lv_label_set_text(label_verse, "LittleFS Mount Failed!");
    lv_tick_inc(5);
    lv_timer_handler();
    while (1) delay(1000);
  }

  // 6. If no Wi-Fi credentials saved yet, launch AP Config Mode immediately
  if (cfg_ssid.length() == 0) {
    enterConfigMode();
  }

  // 7. Connect to saved Wi-Fi (with 15s timeout -> fallback to Config Mode)
  lv_label_set_text(label_verse, ("Connecting to:\n" + cfg_ssid).c_str());
  lv_tick_inc(5);
  lv_timer_handler();

  WiFi.mode(WIFI_STA);
  WiFi.begin(cfg_ssid.c_str(), cfg_pass.c_str());

  unsigned long wifiStart = millis();
  while (WiFi.status() != WL_CONNECTED) {
    if (isConfigTriggerHeld() || (millis() - wifiStart > 15000)) {
      enterConfigMode();
    }
    lv_tick_inc(50);
    lv_timer_handler();
    delay(50);
  }

  configTzTime(cfg_tz.c_str(), NTP_SERVER);
  randomSeed(esp_random());

  struct tm timeinfo;
  while (!getLocalTime(&timeinfo, 500)) {
    lv_tick_inc(50);
    lv_timer_handler();
  }

  updateClockAndVerse();
  lv_tick_inc(5);
  lv_timer_handler();
}

void loop() {
  // Check for 3-second hold on BOOT button (GPIO 0) to enter Setup Mode
  if (isConfigTriggerHeld()) {
    if (holdStartMs == 0) {
      holdStartMs = millis();
    } else if (millis() - holdStartMs >= 3000) {
      enterConfigMode();
    }
  } else {
    holdStartMs = 0;
  }

  lv_tick_inc(5);
  lv_timer_handler();
  updateClockAndVerse();
  delay(5);
}