#pragma once
// Persönliche Einstellungen liegen im Flash des ESP32 (NVS), nicht im Programm.
// So enthält die Firmware keine Geheimnisse und kann per Update verteilt werden.
// Eingabe über das Setup-Portal "Organizer-Setup" (beim Start den Bildschirm berühren).

#include <Preferences.h>
#include "config.h"

static String cfgUrl;       // Google-Script Web-App-URL (/exec)
static String cfgToken;     // geheimes Wort
static String cfgGhToken;   // optional: GitHub-Token (nur bei privatem Repository)

static bool isPlaceholder(const char* s) { return !s || !s[0] || strstr(s, "HIER-") != nullptr; }

static void settingsSave() {
  Preferences p;
  p.begin("organizer", false);
  p.putString("url", cfgUrl);
  p.putString("token", cfgToken);
  p.putString("ghtoken", cfgGhToken);
  p.end();
}

static void settingsLoad() {
  Preferences p;
  p.begin("organizer", true);
  cfgUrl     = p.isKey("url")     ? p.getString("url")     : "";
  cfgToken   = p.isKey("token")   ? p.getString("token")   : "";
  cfgGhToken = p.isKey("ghtoken") ? p.getString("ghtoken") : "";
  p.end();
  // Übernahme aus config.h (ältere Versionen hatten URL/Token dort)
  bool save = false;
  if (!cfgUrl.length() && !isPlaceholder(SCRIPT_URL))     { cfgUrl = SCRIPT_URL;     save = true; }
  if (!cfgToken.length() && !isPlaceholder(SCRIPT_TOKEN)) { cfgToken = SCRIPT_TOKEN; save = true; }
  cfgUrl.trim(); cfgToken.trim(); cfgGhToken.trim();
  if (save) settingsSave();
}

// Kleiner Zähler-Speicher für Update-Status
static int  nvsGetInt(const char* key, int def) { Preferences p; p.begin("organizer", true); int v = p.isKey(key) ? p.getInt(key, def) : def; p.end(); return v; }
static void nvsPutInt(const char* key, int v)   { Preferences p; p.begin("organizer", false); p.putInt(key, v); p.end(); }
