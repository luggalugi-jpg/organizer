#pragma once
// Spotify: "Läuft gerade" anzeigen und steuern (Wiedergabe auf Handy/PC/Lautsprecher).
// Das Zugriffs-Token holt sich der Organizer über dein Google-Script,
// dort liegen Client-Secret und Refresh-Token sicher.
// Steuern (Play/Pause/Weiter/Lautstärke) geht nur mit Spotify Premium.

#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "model.h"
#include "settings.h"

static char     sp_token[512] = "";
static int      sp_coverW = 300;          // Breite des gewählten Coverbilds
static uint32_t sp_tokenUntil = 0;

// Von Organizer.ino bereitgestellt
static bool   httpGet(const String& url, String& body);
static String urlEncode(const char* s);

static bool spEnsureToken(MusicState& m) {
  if (sp_token[0] && (int32_t)(sp_tokenUntil - millis()) > 0) return true;
  String body;
  String url = cfgUrl + "?token=" + urlEncode(cfgToken.c_str()) + "&action=spotify";
  if (!httpGet(url, body)) { strncpy(m.status, "Google-Script nicht erreichbar", sizeof(m.status)); return false; }
  JsonDocument doc;
  if (deserializeJson(doc, body)) { strncpy(m.status, "Antwort vom Script ungültig", sizeof(m.status)); return false; }
  if (!(doc["ok"] | false)) {
    const char* e = doc["error"] | "?";
    if (!strcmp(e, "not_configured") || !strcmp(e, "not_connected")) m.configured = false;
    else if (!strcmp(e, "unauthorized")) strncpy(m.status, "Token falsch (Setup-Portal / Code.gs)", sizeof(m.status));
    else snprintf(m.status, sizeof(m.status), "Spotify-Fehler: %s", e);
    return false;
  }
  m.configured = true;
  strncpy(sp_token, doc["access_token"] | "", sizeof(sp_token) - 1);
  int ttl = doc["expires_in"] | 600;
  sp_tokenUntil = millis() + (uint32_t)(ttl > 90 ? ttl - 60 : 30) * 1000UL;
  return sp_token[0] != 0;
}

// Eine Anfrage an api.spotify.com. Verbindung bleibt offen (schneller).
static int spCall(MusicState& m, const char* method, const String& path, String* out) {
  static WiFiClientSecure cli;
  static HTTPClient http;
  static bool init = false;
  if (!init) { cli.setInsecure(); http.setReuse(true); http.setTimeout(6000); init = true; }

  for (int attempt = 0; attempt < 2; attempt++) {
    if (!spEnsureToken(m)) return -1;
    if (!http.begin(cli, "https://api.spotify.com/v1" + path)) return -1;
    http.addHeader("Authorization", String("Bearer ") + sp_token);
    if (strcmp(method, "GET") != 0) http.addHeader("Content-Length", "0");
    int code = http.sendRequest(method, (uint8_t*)nullptr, 0);
    if (code == 401) {                 // Token abgelaufen -> neu holen und nochmal
      http.end(); sp_token[0] = 0; continue;
    }
    if (out && code == 200) *out = http.getString();
    http.end();
    return code;
  }
  return 401;
}

// Cover herunterladen und in das 150x150-Sprite zeichnen
static bool spLoadCover(MusicState& m, LGFX_Sprite& cover) {
  if (!m.coverUrl[0]) return false;
  WiFiClientSecure c; c.setInsecure();
  HTTPClient h; h.setTimeout(8000);
  if (!h.begin(c, m.coverUrl)) return false;
  int code = h.GET();
  bool ok = false;
  if (code == 200) {
    int len = h.getSize();
    if (len <= 0 || len > 300000) len = 300000;
    uint8_t* buf = (uint8_t*)heap_caps_malloc(len, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (buf) {
      WiFiClient* s = h.getStreamPtr();
      int got = 0; uint32_t t0 = millis();
      while (h.connected() && got < len && millis() - t0 < 8000) {
        int av = s->available();
        if (av > 0) got += s->readBytes(buf + got, min(av, len - got));
        else delay(2);
        if (h.getSize() > 0 && got >= h.getSize()) break;
      }
      if (got > 0) {
        cover.fillScreen(0x1E2731u);
        float scale = 150.0f / (float)(sp_coverW > 0 ? sp_coverW : 300);
        ok = cover.drawJpg(buf, got, 0, 0, 150, 150, 0, 0, scale, scale);
      }
      free(buf);
    }
  }
  h.end();
  return ok;
}

// Aktuellen Stand abfragen. Rückgabe true = Titel hat gewechselt (Cover neu laden)
static bool spPoll(MusicState& m) {
  String body;
  int code = spCall(m, "GET", "/me/player?additional_types=episode", &body);
  m.loaded = true;
  if (code == 204 || code == 202) {        // nichts aktiv
    m.active = false; m.playing = false; m.status[0] = 0; return false;
  }
  if (code != 200) {
    if (code > 0 && m.configured) snprintf(m.status, sizeof(m.status), "Spotify antwortet nicht (%d)", code);
    if (code == -1 && !m.configured) m.active = false;
    return false;
  }
  JsonDocument filter;
  filter["is_playing"] = true;
  filter["progress_ms"] = true;
  filter["device"]["name"] = true;
  filter["device"]["volume_percent"] = true;
  JsonObject it = filter["item"].to<JsonObject>();
  it["id"] = true; it["name"] = true; it["duration_ms"] = true;
  it["artists"][0]["name"] = true;
  it["album"]["name"] = true;
  it["album"]["images"][0]["url"] = true;
  it["album"]["images"][0]["width"] = true;
  it["show"]["name"] = true;
  it["images"][0]["url"] = true;
  it["images"][0]["width"] = true;

  JsonDocument doc;
  if (deserializeJson(doc, body, DeserializationOption::Filter(filter))) {
    strncpy(m.status, "Spotify-Antwort unlesbar", sizeof(m.status)); return false;
  }
  JsonObject item = doc["item"];
  if (item.isNull()) { m.active = false; m.playing = false; return false; }

  m.active  = true;
  m.playing = doc["is_playing"] | false;
  m.progressMs  = doc["progress_ms"] | 0;
  m.durationMs  = item["duration_ms"] | 0;
  m.fetchedAtMs = millis();
  m.volume = doc["device"]["volume_percent"] | -1;
  strncpy(m.device, doc["device"]["name"] | "", sizeof(m.device) - 1);
  strncpy(m.title, item["name"] | "", sizeof(m.title) - 1);

  // Interpreten (max. 2) bzw. Podcast-Name
  m.artist[0] = 0;
  JsonArray artists = item["artists"];
  int n = 0;
  for (JsonObject a : artists) {
    if (n == 2) break;
    if (n) strncat(m.artist, ", ", sizeof(m.artist) - strlen(m.artist) - 1);
    strncat(m.artist, a["name"] | "", sizeof(m.artist) - strlen(m.artist) - 1);
    n++;
  }
  if (!n) strncpy(m.artist, item["show"]["name"] | "", sizeof(m.artist) - 1);
  strncpy(m.album, item["album"]["name"] | "Podcast", sizeof(m.album) - 1);

  // Bild mit ca. 300 px wählen
  JsonArray imgs = item["album"]["images"];
  if (imgs.isNull() || imgs.size() == 0) imgs = item["images"];
  const char* best = nullptr; int bestDiff = 99999, bestW = 300;
  for (JsonObject im : imgs) {
    int w = im["width"] | 300;
    int diff = abs(w - 300);
    if (diff < bestDiff) { bestDiff = diff; best = im["url"]; bestW = w; }
  }

  const char* id = item["id"] | "";
  bool changed = strcmp(id, m.trackId) != 0;
  if (changed) {
    strncpy(m.trackId, id, sizeof(m.trackId) - 1);
    strncpy(m.coverUrl, best ? best : "", sizeof(m.coverUrl) - 1);
    sp_coverW = bestW;
    m.hasCover = false;
  }
  m.status[0] = 0;
  return changed;
}

// Steuerbefehl: 0 zurück, 1 Play/Pause, 2 weiter, 3 leiser, 4 lauter
static void spControl(MusicState& m, int btn) {
  int code = 0;
  switch (btn) {
    case 0: code = spCall(m, "POST", "/me/player/previous", nullptr); break;
    case 1: code = spCall(m, "PUT", m.playing ? "/me/player/pause" : "/me/player/play", nullptr);
            if (code >= 200 && code < 300) m.playing = !m.playing;
            break;
    case 2: code = spCall(m, "POST", "/me/player/next", nullptr); break;
    case 3:
    case 4: {
      int v = (m.volume < 0 ? 50 : m.volume) + (btn == 4 ? 10 : -10);
      if (v < 0) v = 0; if (v > 100) v = 100;
      code = spCall(m, "PUT", "/me/player/volume?volume_percent=" + String(v), nullptr);
      if (code >= 200 && code < 300) m.volume = v;
      break;
    }
  }
  if (code == 403)      strncpy(m.status, "Steuern braucht Spotify Premium", sizeof(m.status));
  else if (code == 404) strncpy(m.status, "Kein aktives Spotify-Gerät", sizeof(m.status));
  else if (code < 0 || code >= 300) snprintf(m.status, sizeof(m.status), "Befehl fehlgeschlagen (%d)", code);
  else m.status[0] = 0;
}
