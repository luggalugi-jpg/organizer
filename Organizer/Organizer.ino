// =====================================================================
//  Organizer für ES3C40P (ESP32-S3, 4" Touch)
//  Zeigt Google Kalender, Google Tasks und Raumklima (SHT31-D).
//
//  Einstellungen: config.h
//  Anleitung:     ANLEITUNG.md
//
//  Neu: Termin-Erinnerung mit Ton, Spotify-Seite ("Musik").
//
//  Bibliotheken (Arduino Bibliotheksverwalter):
//    - LovyanGFX     (lovyan03)
//    - ArduinoJson   (Benoit Blanchon), Version 7
//    - WiFiManager   (tzapu)
// =====================================================================

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <WiFiManager.h>
#include <ArduinoJson.h>

#include "config.h"
#include "version.h"
#include "settings.h"
#include "lgfx_es3c40p.h"
#include "model.h"
#include "ui.h"
#include "audio.h"
#include "spotify.h"
#include "ota.h"

// Mehr Stack für den Hauptprozess (HTTPS/TLS braucht viel Platz)
SET_LOOP_TASK_STACK_SIZE(16 * 1024);

static LGFX        lcd;
static LGFX_Sprite canvas(&lcd);
static LGFX_Sprite coverSprite(&lcd);
static bool        useCanvas = false;

static AppData d;
static UiState ui;
static bool    dirty = true;

static uint32_t lastSyncMs   = 0;
static uint32_t lastSensorMs = 0;
static int      lastMinute   = -1;
static bool     syncSoon     = false;
static uint32_t syncSoonAt   = 0;
static uint32_t lastMusicMs  = 0;
static bool     musicSoon    = false;
static uint32_t musicSoonAt  = 0;
static time_t   lastSecond   = 0;

static void applyBrightness();
static bool otaManualSoon = false;
static uint32_t bootMs = 0;

// ---------------------------------------------------------------------
//  Zeichnen
// ---------------------------------------------------------------------

static void render() {
  time_t now = time(nullptr);
  if (useCanvas) {
    drawScreen(&canvas, d, ui, now, millis());
    canvas.pushSprite(0, 0);
  } else {
    lcd.startWrite();
    drawScreen(&lcd, d, ui, now, millis());
    lcd.endWrite();
  }
  dirty = false;
}

static void message(const char* l1, const char* l2 = nullptr, const char* l3 = nullptr, const char* l4 = nullptr) {
  lcd.fillScreen(COL_BG);
  lcd.setTextDatum(textdatum_t::top_left);
  lcd.setFont(F_BOLD); lcd.setTextColor(COL_ACCENT);
  lcd.drawString(l1, 24, 30);
  lcd.setFont(F_TEXT); lcd.setTextColor(COL_TEXT);
  int y = 90;
  for (const char* l : {l2, l3, l4}) {
    if (l) { lcd.drawString(l, 24, y); y += 44; }
  }
}

// Farbtest beim Start (zum Prüfen von DISPLAY_INVERT / DISPLAY_BGR)
static void splash() {
  lcd.fillScreen(COL_BG);
  lcd.setFont(F_BOLD); lcd.setTextColor(COL_TEXT);
  lcd.setTextDatum(textdatum_t::top_center);
  lcd.drawString("Organizer", 240, 40);
  const uint32_t cols[3] = {0xFF0000u, 0x00FF00u, 0x0000FFu};
  const char* names[3]   = {"ROT", "GRÜN", "BLAU"};
  lcd.setFont(F_TEXT);
  for (int i = 0; i < 3; i++) {
    int x = 40 + i * 140;
    lcd.fillRoundRect(x, 110, 120, 80, 10, cols[i]);
    lcd.setTextColor(COL_TEXT);
    lcd.drawString(names[i], x + 60, 200);
  }
  lcd.setFont(F_SMALL); lcd.setTextColor(COL_DIM);
  lcd.drawString("Version " FW_VERSION, 240, 72);
  lcd.drawString("Für Einstellungen (WLAN, Script) jetzt den Bildschirm berühren", 240, 270);
}

// ---------------------------------------------------------------------
//  SHT31-D (über den I2C-Bus des Touch-Controllers)
// ---------------------------------------------------------------------

static uint8_t shtAddr = 0x44;

static uint8_t shtCrc(const uint8_t* data, int len) {
  uint8_t crc = 0xFF;
  for (int i = 0; i < len; i++) {
    crc ^= data[i];
    for (int b = 0; b < 8; b++) crc = (crc & 0x80) ? (crc << 1) ^ 0x31 : (crc << 1);
  }
  return crc;
}

static bool shtRead(float& t, float& h) {
  const uint8_t cmd[2] = {0x24, 0x00};   // Einzelmessung, hohe Genauigkeit
  if (lgfx::i2c::transactionWrite(ORG_I2C_PORT, shtAddr, cmd, 2, 100000).has_error()) return false;
  delay(20);
  uint8_t buf[6];
  if (lgfx::i2c::transactionRead(ORG_I2C_PORT, shtAddr, buf, 6, 100000).has_error()) return false;
  if (shtCrc(buf, 2) != buf[2] || shtCrc(buf + 3, 2) != buf[5]) return false;
  uint16_t rt = (buf[0] << 8) | buf[1];
  uint16_t rh = (buf[3] << 8) | buf[4];
  t = -45.0f + 175.0f * rt / 65535.0f + TEMP_OFFSET;
  h = 100.0f * rh / 65535.0f + HUM_OFFSET;
  if (h < 0) h = 0; if (h > 100) h = 100;
  return true;
}

static void sensorInit() {
  float t, h;
  for (uint8_t a : {0x44, 0x45}) {
    shtAddr = a;
    if (shtRead(t, h)) { d.haveSensor = true; d.temp = t; d.hum = h; Serial.printf("SHT31 an 0x%02X\n", a); return; }
  }
  Serial.println("SHT31 nicht gefunden");
}

static void sensorUpdate() {
  if (!d.haveSensor) return;
  float t, h;
  if (shtRead(t, h)) {
    // leicht glätten
    d.temp = isnan(d.temp) ? t : d.temp * 0.7f + t * 0.3f;
    d.hum  = isnan(d.hum)  ? h : d.hum  * 0.7f + h * 0.3f;
    dirty = true;
  }
}

// ---------------------------------------------------------------------
//  Google-Script abfragen
// ---------------------------------------------------------------------

static bool scriptConfigured() {
  return cfgUrl.startsWith("https://") && cfgToken.length() > 0 && !isPlaceholder(cfgUrl.c_str());
}

static String urlEncode(const char* s) {
  String out;
  const char* hex = "0123456789ABCDEF";
  for (; *s; s++) {
    char c = *s;
    if (isalnum((unsigned char)c) || c == '-' || c == '_' || c == '.' || c == '~') out += c;
    else { out += '%'; out += hex[(c >> 4) & 0xF]; out += hex[c & 0xF]; }
  }
  return out;
}

static bool httpGet(const String& url, String& body) {
  WiFiClientSecure client;
  client.setInsecure();   // Zertifikat wird nicht geprüft (Token schützt den Zugriff)
  HTTPClient http;
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setTimeout(15000);
  if (!http.begin(client, url)) return false;
  int code = http.GET();
  bool ok = (code == 200);
  if (ok) body = http.getString();
  else Serial.printf("HTTP-Fehler %d\n", code);
  http.end();
  return ok;
}

// Zeichen ersetzen, die die Schrift nicht kennt
static void cleanText(char* s) {
  char* w = s;
  for (char* r = s; *r; ) {
    uint8_t c = (uint8_t)*r;
    if (c == 0xE2 && (uint8_t)r[1] == 0x80 && (uint8_t)r[2] == 0x9E) { *w++ = '"'; r += 3; continue; } // „
    if (c >= 0xF0) { r += 4; continue; }   // Emojis überspringen
    *w++ = *r++;
  }
  *w = 0;
  // führende Leerzeichen entfernen
  char* p = s; while (*p == ' ') p++;
  if (p != s) memmove(s, p, strlen(p) + 1);
}

static uint32_t parseColor(const char* c) {
  if (!c || c[0] != '#') return 0;
  return (uint32_t)strtoul(c + 1, nullptr, 16);
}

static void syncNow() {
  if (!scriptConfigured()) {
    strncpy(d.status, "Script-URL fehlt: beim Start Bildschirm berühren", sizeof(d.status));
    d.syncError = true; dirty = true; return;
  }
  if (WiFi.status() != WL_CONNECTED) { d.wifiOk = false; dirty = true; return; }

  d.syncing = true; render();

  // Erst abgehakte Aufgaben an Google melden
  for (int i = 0; i < d.taskCount; i++) {
    TaskItem& t = d.tasks[i];
    if (t.doneLocal && !t.doneSent && millis() - t.doneAtMs >= 4000) {
      String body;
      String url = cfgUrl + "?token=" + urlEncode(cfgToken.c_str()) +
                   "&action=done&list=" + urlEncode(t.list) + "&id=" + urlEncode(t.id);
      if (httpGet(url, body) && body.indexOf("\"ok\":true") >= 0) t.doneSent = true;
    }
  }

  // Dann alles neu laden
  String body;
  String url = cfgUrl + "?token=" + urlEncode(cfgToken.c_str());
  bool ok = httpGet(url, body);
  static JsonDocument doc;
  doc.clear();
  if (ok) {
    DeserializationError err = deserializeJson(doc, body);
    if (err) { ok = false; Serial.printf("JSON-Fehler: %s\n", err.c_str()); }
    else if (!(doc["ok"] | false)) {
      ok = false;
      const char* e = doc["error"] | "?";
      snprintf(d.status, sizeof(d.status), strcmp(e, "unauthorized") == 0 ? "Token falsch (Setup-Portal / Code.gs)" : "Script-Fehler: %s", e);
    }
  } else {
    strncpy(d.status, "Google-Script nicht erreichbar", sizeof(d.status));
  }

  if (ok) {
    d.eventCount = 0;
    for (JsonObject e : doc["events"].as<JsonArray>()) {
      if (d.eventCount >= MAX_EVENTS) break;
      CalEvent& ev = d.events[d.eventCount++];
      strncpy(ev.title, e["t"] | "", sizeof(ev.title) - 1); ev.title[sizeof(ev.title) - 1] = 0;
      cleanText(ev.title);
      ev.start  = (time_t)(e["s"] | 0LL);
      ev.end    = (time_t)(e["e"] | 0LL);
      ev.allDay = (e["a"] | 0) == 1;
      ev.color  = parseColor(e["c"] | "");
    }

    // Lokal abgehakte, aber noch nicht gemeldete Aufgaben behalten
    static TaskItem pending[MAX_TASKS];   // static: nicht auf dem Stack (zu groß)
    int np = 0;
    for (int i = 0; i < d.taskCount; i++)
      if (d.tasks[i].doneLocal && !d.tasks[i].doneSent && np < MAX_TASKS) pending[np++] = d.tasks[i];

    d.taskCount = 0;
    for (JsonObject t : doc["tasks"].as<JsonArray>()) {
      if (d.taskCount >= MAX_TASKS) break;
      TaskItem& tk = d.tasks[d.taskCount];
      memset(&tk, 0, sizeof(tk));
      strncpy(tk.id,    t["id"] | "", sizeof(tk.id) - 1);
      strncpy(tk.list,  t["l"]  | "", sizeof(tk.list) - 1);
      strncpy(tk.title, t["t"]  | "", sizeof(tk.title) - 1);
      strncpy(tk.due,   t["d"]  | "", sizeof(tk.due) - 1);
      cleanText(tk.title);
      for (int k = 0; k < np; k++)
        if (strcmp(pending[k].id, tk.id) == 0) { tk.doneLocal = true; tk.doneAtMs = pending[k].doneAtMs; }
      d.taskCount++;
    }
    d.haveData = true; d.syncError = false; d.status[0] = 0;
    d.lastSync = time(nullptr);
    Serial.printf("Sync ok: %d Termine, %d Aufgaben\n", d.eventCount, d.taskCount);
  } else {
    d.syncError = true;
  }
  d.syncing = false;
  lastSyncMs = millis();
  dirty = true;
}

// ---------------------------------------------------------------------
//  Update-Anzeige und Hinweise
// ---------------------------------------------------------------------

static void otaScreen(const char* l1, const char* l2, int percent) {
  lcd.setBrightness(BRIGHT_DAY);
  lcd.fillScreen(COL_BG);
  lcd.setTextDatum(textdatum_t::middle_center);
  lcd.setFont(F_BOLD); lcd.setTextColor(COL_ACCENT);
  lcd.drawString(l1, UI_W / 2, 110);
  lcd.setFont(F_TEXT); lcd.setTextColor(COL_TEXT);
  lcd.drawString(l2, UI_W / 2, 150);
  int x = 60, w = UI_W - 120, y = 190;
  lcd.fillRoundRect(x, y, w, 14, 7, COL_PANEL2);
  lcd.fillRoundRect(x, y, w * percent / 100, 14, 7, COL_ACCENT);
  lcd.setFont(F_SMALL); lcd.setTextColor(COL_DIM);
  lcd.drawString("Bitte nicht ausschalten", UI_W / 2, 240);
}

static void showToast(const String& msg, uint32_t ms = 6000) {
  if (!msg.length()) return;
  strncpy(d.toast, msg.c_str(), sizeof(d.toast) - 1);
  d.toast[sizeof(d.toast) - 1] = 0;
  d.toastUntil = millis() + ms;
  dirty = true;
}

// ---------------------------------------------------------------------
//  Erinnerungen
// ---------------------------------------------------------------------

// Im RTC-Speicher: überlebt Neustarts, damit eine Erinnerung nicht wiederholt wird
RTC_NOINIT_ATTR static uint32_t remKeys[48];
RTC_NOINIT_ATTR static int      remKeyPos;
RTC_NOINIT_ATTR static uint32_t remMagic;

static uint32_t eventKey(const CalEvent& e, uint32_t salt) {
  uint32_t h = 2166136261u ^ salt;
  for (const char* p = e.title; *p; p++) { h ^= (uint8_t)*p; h *= 16777619u; }
  return h ^ (uint32_t)e.start;
}
static void remInit() {
  if (remMagic != 0x5EED1234 || esp_reset_reason() == ESP_RST_POWERON) {
    memset(remKeys, 0, sizeof(remKeys)); remKeyPos = 0; remMagic = 0x5EED1234;
  }
  if (remKeyPos < 0 || remKeyPos >= 48) remKeyPos = 0;
}
static bool alreadyReminded(uint32_t k) {
  for (uint32_t x : remKeys) if (x == k) return true;
  return false;
}
static void markReminded(uint32_t k) {
  remKeys[remKeyPos] = k; remKeyPos = (remKeyPos + 1) % 48;
}

static bool isNightNow() {
  time_t now = time(nullptr);
  struct tm tmv; localtime_r(&now, &tmv);
  return (now > 1700000000) &&
         (NIGHT_FROM > NIGHT_TO ? (tmv.tm_hour >= NIGHT_FROM || tmv.tm_hour < NIGHT_TO)
                                : (tmv.tm_hour >= NIGHT_FROM && tmv.tm_hour < NIGHT_TO));
}
static bool soundAllowed() { return !(SOUND_NIGHT_MUTE && isNightNow()); }

static void showReminder(const CalEvent& e, int sound) {
  strncpy(d.rem.title, e.title, sizeof(d.rem.title) - 1);
  d.rem.start = e.start; d.rem.end = e.end; d.rem.show = true;
  lcd.setBrightness(BRIGHT_DAY);
  if (soundAllowed()) playSound(sound);
  dirty = true;
}

static void checkReminders() {
  time_t now = time(nullptr);
  if (now < 1700000000 || !d.haveData) return;
  for (int i = 0; i < d.eventCount; i++) {
    const CalEvent& e = d.events[i];
    if (e.allDay) continue;
    long lead = (long)(e.start - now);
    if (REMIND_MINUTES > 0 && lead <= REMIND_MINUTES * 60L && lead > 60) {
      uint32_t k = eventKey(e, 1);
      if (!alreadyReminded(k)) { markReminded(k); showReminder(e, SOUND_REMIND); return; }
    }
    if (REMIND_AT_START && lead <= 0 && lead > -120) {
      uint32_t k = eventKey(e, 2);
      if (!alreadyReminded(k)) { markReminded(k); showReminder(e, SOUND_NOW); return; }
    }
  }
  // Popup 10 Minuten nach Beginn automatisch schließen
  if (d.rem.show && now > d.rem.start + 600) { d.rem.show = false; applyBrightness(); dirty = true; }
}

// ---------------------------------------------------------------------
//  Musik (Spotify)
// ---------------------------------------------------------------------

static void musicPoll() {
  if (!scriptConfigured() || WiFi.status() != WL_CONNECTED) return;
  bool changed = spPoll(d.music);
  if (changed && d.music.coverUrl[0] && coverSprite.width() > 0) {
    d.music.hasCover = spLoadCover(d.music, coverSprite);
  }
  lastMusicMs = millis();
  dirty = true;
}

// ---------------------------------------------------------------------
//  Touch
// ---------------------------------------------------------------------

static bool     touching = false, dragging = false;
static int      tStartX, tStartY, tLastY, scrollStart;
static uint32_t lastDragDraw = 0;

static void onTap(int x, int y) {
  TapResult r = hitTest(d, ui, x, y);
  switch (r.action) {
    case TAP_PAGE:
      if (ui.page == (Page)r.index) {   // nochmal tippen = nach oben
        if (int* s = scrollPtr(ui)) *s = 0;
      }
      ui.page = (Page)r.index; dirty = true;
      if (ui.page == PAGE_MUSIC) { musicSoon = true; musicSoonAt = millis(); }
      break;
    case TAP_TOGGLE_TASK: {
      TaskItem& t = d.tasks[r.index];
      if (t.doneSent) break;                  // schon gemeldet
      t.doneLocal = !t.doneLocal;             // 4 s lang rückgängig machbar
      t.doneAtMs = millis();
      if (t.doneLocal) {
        syncSoon = true; syncSoonAt = millis() + 4500;
        if (SOUND_TASK_DONE && soundAllowed()) playSound(SOUND_DONE);
      }
      dirty = true; break;
    }
    case TAP_REFRESH:
      syncSoon = true; syncSoonAt = millis();
      otaManualSoon = true;
      break;
    case TAP_DISMISS:
      d.rem.show = false; applyBrightness(); dirty = true; break;
    case TAP_TEST_SOUND:
      playSound(SOUND_TEST);
      showToast(aud_status);
      break;
    case TAP_MUSIC:
      render();                                  // sofort reagieren
      spControl(d.music, r.index);
      dirty = true;
      musicSoon = true; musicSoonAt = millis() + 500;
      break;
    default: break;
  }
}

static void handleTouch() {
  int32_t x, y;
  bool pressed = lcd.getTouch(&x, &y);
  if (pressed) {
#if TOUCH_DEBUG
    lcd.fillCircle(x, y, 4, COL_RED);
    Serial.printf("Touch %d,%d\n", (int)x, (int)y);
#endif
    if (!touching) {
      touching = true; dragging = false;
      tStartX = x; tStartY = y; tLastY = y;
      int* s = scrollPtr(ui); scrollStart = s ? *s : 0;
    } else {
      tLastY = y;
      int* s = scrollPtr(ui);
      if (s && tStartY > CONT_Y && tStartY < TAB_Y && abs(y - tStartY) > 10) dragging = true;
      if (dragging && s && millis() - lastDragDraw > 40) {
        int v = scrollStart - (y - tStartY);
        if (v < 0) v = 0; if (v > ui.maxScroll) v = ui.maxScroll;
        if (v != *s) { *s = v; render(); }
        lastDragDraw = millis();
      }
    }
  } else if (touching) {
    touching = false;
    if (!dragging) onTap(tStartX, tStartY);
    dragging = false;
  }
}

// ---------------------------------------------------------------------
//  Setup / Loop
// ---------------------------------------------------------------------

static void applyBrightness() {
  time_t now = time(nullptr);
  struct tm tmv; localtime_r(&now, &tmv);
  bool night = (now > 1700000000) &&
               (NIGHT_FROM > NIGHT_TO ? (tmv.tm_hour >= NIGHT_FROM || tmv.tm_hour < NIGHT_TO)
                                      : (tmv.tm_hour >= NIGHT_FROM && tmv.tm_hour < NIGHT_TO));
  lcd.setBrightness((night && !d.rem.show) ? BRIGHT_NIGHT : BRIGHT_DAY);
}

void setup() {
  Serial.begin(115200);
  pinMode(AUD_PIN_EN, OUTPUT); digitalWrite(AUD_PIN_EN, HIGH);   // Verstärker aus

  lcd.init();
  lcd.setRotation(DISPLAY_ROTATION);
  lcd.setBrightness(BRIGHT_DAY);

  canvas.setColorDepth(16);
  canvas.setPsram(true);
  useCanvas = canvas.createSprite(UI_W, UI_H) != nullptr;
  coverSprite.setColorDepth(16);
  coverSprite.setPsram(true);
  if (coverSprite.createSprite(150, 150)) g_cover = &coverSprite;

  splash();

  // 2,5 s Zeit, um durch Berühren das Setup-Portal zu öffnen
  bool openPortal = false;
  uint32_t t0 = millis();
  while (millis() - t0 < 2500) {
    int32_t x, y;
    if (lcd.getTouch(&x, &y)) { openPortal = true; break; }
    delay(20);
  }

  remInit();
  sensorInit();
  d.soundOk = audioInit();
  settingsLoad();

  // Setup-Portal: WLAN + Script-URL + Token (+ optional GitHub-Token)
  static WiFiManager wm;
  static WiFiManagerParameter pUrl("url", "Google-Script-URL (endet auf /exec)", cfgUrl.c_str(), 200);
  static WiFiManagerParameter pTok("token", "Geheimes Wort (TOKEN aus Code.gs)", cfgToken.c_str(), 80);
  static WiFiManagerParameter pGh("gh", "GitHub-Token (nur bei privatem Repository, sonst leer)", cfgGhToken.c_str(), 120);
  wm.addParameter(&pUrl);
  wm.addParameter(&pTok);
  wm.addParameter(&pGh);
  auto saveParams = []() {
    cfgUrl = pUrl.getValue(); cfgToken = pTok.getValue(); cfgGhToken = pGh.getValue();
    cfgUrl.trim(); cfgToken.trim(); cfgGhToken.trim();
    settingsSave();
  };
  wm.setSaveConfigCallback(saveParams);
  wm.setSaveParamsCallback(saveParams);
  wm.setConnectTimeout(20);
  wm.setTitle("Organizer");
  wm.setAPCallback([](WiFiManager*) {
    message("Einstellungen",
            "1. Handy mit WLAN \"Organizer-Setup\" verbinden",
            "2. Es öffnet sich eine Seite (sonst 192.168.4.1)",
            "3. WLAN, Script-URL und Token eintragen");
  });
  if (openPortal) {
    wm.setConfigPortalTimeout(300);                 // 5 Minuten, danach normal weiter
    wm.startConfigPortal("Organizer-Setup");
    wm.setConfigPortalTimeout(0);
  }
  message("Verbinde mit WLAN ...");
  d.wifiOk = wm.autoConnect("Organizer-Setup");
  WiFi.setAutoReconnect(true);
  if (!scriptConfigured()) Serial.println("Script-URL/Token fehlen -> Setup-Portal nutzen");

  message("Hole Uhrzeit ...");
  configTzTime(TZ_INFO, "pool.ntp.org", "time.google.com");
  for (int i = 0; i < 50 && time(nullptr) < 1700000000; i++) delay(200);

  bootMs = millis();
  showToast(otaBootCheck(), 8000);
  if (aud_resetDuringSound) showToast(String(aud_status[0] && !d.soundOk ? aud_status : "Neustart beim Ton: Lautstärke halbiert"), 10000);
  applyBrightness();
  render();
  syncNow();
}

void loop() {
  handleTouch();

  bool wifi = WiFi.status() == WL_CONNECTED;
  if (wifi != d.wifiOk) { d.wifiOk = wifi; dirty = true; }

  // Minutenwechsel -> Uhr neu zeichnen, Helligkeit prüfen
  time_t now = time(nullptr);
  struct tm tmv; localtime_r(&now, &tmv);
  if (tmv.tm_min != lastMinute) {
    lastMinute = tmv.tm_min;
    applyBrightness();
    dirty = true;
  }

  if (millis() - lastSensorMs > 10000) { lastSensorMs = millis(); sensorUpdate(); }

  // Jede Sekunde: Erinnerungen prüfen, Musik-Fortschritt weiterlaufen lassen
  if (now != lastSecond) {
    lastSecond = now;
    checkReminders();
    if (ui.page == PAGE_MUSIC && d.music.playing && !d.rem.show) dirty = true;
    if (d.toast[0] && (int32_t)(d.toastUntil - millis()) <= 0) { d.toast[0] = 0; dirty = true; }
  }

  // Neue Version bestätigen, sobald sie sich bewährt hat (Rollback-Schutz)
  if (!ota_marked && ((d.haveData && millis() - bootMs > 120000) || (d.wifiOk && millis() - bootMs > 240000) || millis() - bootMs > 600000)) {
    otaMarkValid();
  }

  if (!touching) {
    // Updates: 2 Minuten nach dem Start, dann alle OTA_CHECK_HOURS Stunden, oder nach Tippen auf die obere Leiste
    bool otaDue = ota_marked && !d.rem.show &&
                  ((ota_lastCheck == 0 && millis() - bootMs > 120000) ||
                   (ota_lastCheck != 0 && millis() - ota_lastCheck > OTA_CHECK_HOURS * 3600000UL));
    if (otaManualSoon && ota_marked) { otaManualSoon = false; showToast(otaCheck(true)); dirty = true; }
    else if (otaDue) { String r = otaCheck(false); if (r.length()) showToast(r); dirty = true; }

    // Spotify: auf der Musik-Seite oft, sonst selten (für den grünen Punkt im Reiter)
    uint32_t musicEvery = (ui.page == PAGE_MUSIC && !d.rem.show) ? SPOTIFY_POLL_SEC * 1000UL
                        : (d.music.configured ? 60000UL : 1800000UL);
    if ((musicSoon && (int32_t)(millis() - musicSoonAt) >= 0) || millis() - lastMusicMs > musicEvery) {
      musicSoon = false;
      musicPoll();
      lastMusicMs = millis();
    }
    if ((syncSoon && (int32_t)(millis() - syncSoonAt) >= 0) ||
        millis() - lastSyncMs > (uint32_t)SYNC_MINUTES * 60000UL) {
      syncSoon = false;
      syncNow();
    }
    if (dirty) render();
  }
  delay(15);
}
