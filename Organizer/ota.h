#pragma once
// Updates aus dem GitHub-Repository (Ordner firmware/ mit version.json + organizer.bin).
// Sicherheitsnetz: Eine neue Version muss sich nach dem Start erst bewähren
// (WLAN + erfolgreiches Laden). Stürzt sie vorher ab, startet der ESP32
// automatisch wieder die alte Version, und dieses Update wird gesperrt.

#include <Update.h>
#include <esp_ota_ops.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "config.h"
#include "version.h"
#include "settings.h"

// Arduino-Kern: Gültigkeit erst später bestätigen (Rollback-Schutz aktiv lassen)
extern "C" bool verifyRollbackLater() { return true; }

static bool     ota_marked    = false;
static uint32_t ota_lastCheck = 0;

// Von Organizer.ino bereitgestellt
static void otaScreen(const char* l1, const char* l2, int percent);

static bool otaBegin(HTTPClient& h, WiFiClientSecure& c, const String& path) {
  String url;
  if (cfgGhToken.length()) {   // privates Repository über die GitHub-API
    url = String("https://api.github.com/repos/") + OTA_REPO + "/contents/" + path + "?ref=" + OTA_BRANCH;
  } else {                     // öffentliches Repository
    url = String("https://raw.githubusercontent.com/") + OTA_REPO + "/" + OTA_BRANCH + "/" + path +
          "?nocache=" + String(millis());
  }
  c.setInsecure();
  h.setTimeout(15000);
  h.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  h.setUserAgent("Organizer-ESP32");
  if (!h.begin(c, url)) return false;
  if (cfgGhToken.length()) {
    h.addHeader("Authorization", "Bearer " + cfgGhToken);
    h.addHeader("Accept", "application/vnd.github.raw");
    h.addHeader("X-GitHub-Api-Version", "2022-11-28");
  }
  return true;
}

// Beim Start: War ein Update fehlgeschlagen? (dann läuft wieder die alte Version)
// Rückgabe: Text für einen Hinweis oder "".
static String otaBootCheck() {
  int tried = nvsGetInt("ota_tried", 0);
  int last  = nvsGetInt("ota_last", 0);
  String msg;
  if (tried > FW_BUILD) {                       // neue Version hat sich nicht bewährt
    nvsPutInt("ota_bad", tried);
    nvsPutInt("ota_tried", 0);
    msg = "Update " + String(tried) + " fehlgeschlagen, alte Version läuft";
  } else if (last != FW_BUILD && last != 0) {
    msg = "Aktualisiert auf Version " + String(FW_VERSION);
  }
  nvsPutInt("ota_last", FW_BUILD);
  return msg;
}

// Neue Version als funktionierend bestätigen
static void otaMarkValid() {
  if (ota_marked) return;
  esp_ota_mark_app_valid_cancel_rollback();
  nvsPutInt("ota_tried", 0);
  ota_marked = true;
  Serial.printf("Version %s bestätigt\n", FW_VERSION);
}

static bool otaInstall(int build, const char* version, const char* md5, int size) {
  char line[64];
  snprintf(line, sizeof(line), "Version %s", version);
  otaScreen("Update wird installiert", line, 0);

  WiFiClientSecure c; HTTPClient h;
  if (!otaBegin(h, c, "firmware/organizer.bin")) return false;
  int code = h.GET();
  if (code != 200) { Serial.printf("OTA Download %d\n", code); h.end(); return false; }
  int len = h.getSize();
  if (len <= 0) len = size;
  if (len <= 0 || !Update.begin(len)) { Serial.println("OTA: kein Platz (Partitionsschema?)"); h.end(); return false; }
  if (md5 && strlen(md5) == 32) Update.setMD5(md5);

  WiFiClient* s = h.getStreamPtr();
  static uint8_t buf[4096];
  int got = 0, lastPct = -1; uint32_t t0 = millis(), lastData = millis();
  while (got < len && millis() - lastData < 15000) {
    int av = s->available();
    if (av > 0) {
      int n = s->readBytes(buf, min(av, (int)sizeof(buf)));
      if (n > 0) {
        if (Update.write(buf, n) != (size_t)n) break;
        got += n; lastData = millis();
        int pct = (int)((int64_t)got * 100 / len);
        if (pct / 5 != lastPct / 5) { lastPct = pct; otaScreen("Update wird installiert", line, pct); }
      }
    } else {
      delay(5);
    }
  }
  h.end();
  if (got != len || !Update.end(true)) {
    Serial.printf("OTA abgebrochen: %d/%d, Fehler %d\n", got, len, Update.getError());
    Update.abort();
    return false;
  }
  nvsPutInt("ota_tried", build);
  otaScreen("Update fertig", "Neustart ...", 100);
  Serial.printf("OTA ok in %lu s\n", (unsigned long)((millis() - t0) / 1000));
  delay(800);
  ESP.restart();
  return true;
}

// Rückgabe: Statustext (für manuelle Prüfung) oder ""
static String otaCheck(bool manual) {
  ota_lastCheck = millis();
  if (!strlen(OTA_REPO)) return manual ? "Updates nicht eingerichtet" : "";
  if (WiFi.status() != WL_CONNECTED) return "";
  WiFiClientSecure c; HTTPClient h;
  if (!otaBegin(h, c, "firmware/version.json")) return "";
  int code = h.GET();
  if (code != 200) {
    h.end();
    return manual ? "Update-Prüfung fehlgeschlagen (" + String(code) + ")" : "";
  }
  String body = h.getString();
  h.end();
  JsonDocument doc;
  if (deserializeJson(doc, body)) return manual ? "version.json ungültig" : "";
  int build = doc["build"] | 0;
  const char* ver = doc["version"] | "?";
  const char* md5 = doc["md5"] | "";
  int size = doc["size"] | 0;
  if (build <= FW_BUILD) return manual ? "Version " + String(FW_VERSION) + " ist aktuell" : "";
  if (build == nvsGetInt("ota_bad", 0)) return manual ? "Update " + String(build) + " gesperrt (war fehlerhaft)" : "";
  if (!otaInstall(build, ver, md5, size)) return "Update fehlgeschlagen, versuche es später erneut";
  return "";
}
