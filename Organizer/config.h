#pragma once
// =====================================================================
//  Organizer – deine Einstellungen
//  Nur diese Datei musst du anpassen.
// =====================================================================

// ---- Google-Script (siehe ANLEITUNG.md, Schritt 2) -------------------
// Script-URL und geheimes Wort gibst du im Setup-Portal ein
// (beim Start den Bildschirm berühren, dann WLAN "Organizer-Setup").
// Sie werden im ESP32 gespeichert, nicht im Programm.
// Optional: hier eintragen, dann werden sie beim ersten Start übernommen.
#define SCRIPT_URL   "https://script.google.com/macros/s/HIER-DEINE-ID/exec"
#define SCRIPT_TOKEN "HIER-DEIN-GEHEIMES-WORT"

// ---- Updates aus dem Internet ------------------------------------------
// GitHub-Repository mit dem Ordner firmware/ (version.json + organizer.bin)
#define OTA_REPO        "luggalugi-jpg/organizer"
#define OTA_BRANCH      "main"
#define OTA_CHECK_HOURS 3      // so oft nach Updates schauen (plus beim Start)

// Alle wie viele Minuten Termine und Aufgaben neu geladen werden
#define SYNC_MINUTES 5

// ---- Zeit ------------------------------------------------------------
// Zeitzone Deutschland inkl. Sommerzeit
#define TZ_INFO "CET-1CEST,M3.5.0,M10.5.0/3"

// ---- Temperatursensor SHT31-D ----------------------------------------
// Anschluss: VIN -> 3,3 V, GND -> GND, SDA -> IO16, SCL -> IO15
// Korrektur, falls der Sensor durch das Board etwas zu warm misst.
// Mit einem anderen Thermometer vergleichen und anpassen (z. B. -1.5).
#define TEMP_OFFSET   0.0f
#define HUM_OFFSET    0.0f
// Ab dieser Luftfeuchte (%) erscheint der Hinweis "Lüften"
#define HUMIDITY_WARN 60

// ---- Display ---------------------------------------------------------
// Beim Start zeigt der Organizer drei Farbfelder: ROT, GRÜN, BLAU.
// Farben wie ein Negativ (dunkler Hintergrund ist hell)?  -> DISPLAY_INVERT umdrehen
// Rot und Blau vertauscht?                               -> DISPLAY_BGR umdrehen
#define DISPLAY_INVERT   true
#define DISPLAY_BGR      false
// 1 oder 3 = Querformat (3 dreht das Bild um 180°)
#define DISPLAY_ROTATION 1

// ---- Touch -----------------------------------------------------------
// Reagiert der Touch an der falschen Stelle (gespiegelt/gedreht)?
// Dann nacheinander die Werte 0 bis 7 ausprobieren.
// Zum Testen TOUCH_DEBUG auf 1 setzen: dann erscheint bei jeder
// Berührung ein Punkt an der erkannten Stelle.
#define TOUCH_ROTATION 0
#define TOUCH_DEBUG    0

// ---- Ton und Erinnerungen ---------------------------------------------
// Lautsprecher (4–8 Ohm, 1–2 W) an den Anschluss "SPEAK" (1,25 mm, 2-polig)
#define SOUND_VOLUME        50     // 0–100
#define REMIND_MINUTES      15     // so viele Minuten vor einem Termin erinnern (0 = aus)
#define REMIND_AT_START     true   // zusätzlich ein kurzer Ton, wenn der Termin beginnt
#define SOUND_TASK_DONE     true   // kurzes "Pling" beim Abhaken einer Aufgabe
#define SOUND_NIGHT_MUTE    true   // nachts (NIGHT_FROM bis NIGHT_TO) nur Anzeige, kein Ton

// ---- Spotify (optional, siehe ANLEITUNG.md, Schritt 6) ------------------
// Auf der Seite "Musik" alle so viele Sekunden aktualisieren
#define SPOTIFY_POLL_SEC    4

// ---- Helligkeit (0–255) ---------------------------------------------
#define BRIGHT_DAY    200
#define BRIGHT_NIGHT  25
#define NIGHT_FROM    22   // ab 22 Uhr gedimmt
#define NIGHT_TO      7    // bis 7 Uhr
