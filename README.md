# Organizer

Schreibtisch-Organizer auf dem ES3C40P (ESP32-S3, 4" Touch): Google Kalender, Google Tasks, Raumklima (SHT31-D), Termin-Erinnerung mit Ton, Spotify-Fernbedienung. Neue Versionen installiert der Organizer selbst über das Internet.

| Ordner | Inhalt |
|---|---|
| `Organizer/` | Arduino-Sketch (öffnen in der Arduino IDE) |
| `google-script/Code.gs` | Google-Apps-Script (Kalender, Tasks, Spotify-Login) |
| `firmware/` | fertige Firmware für Updates: `organizer.bin` + `version.json` |
| `gehaeuse/` | 3D-Druckdateien für Gehäuse und Ständer |
| `tools/` | Build-Skripte |
| `ANLEITUNG.md` | Einrichtung Schritt für Schritt |

## Neue Version veröffentlichen

```bash
tools/setup_pio.sh            # nur einmal je Umgebung (funktioniert ohne PlatformIO-Registry)
tools/build.sh "Was ist neu"  # zählt FW_BUILD hoch, baut, legt firmware/ an
git add -A && git commit -m "Version X: ..." && git push
```

Der Organizer prüft `firmware/version.json` (2 min nach Start, dann alle 3 h, oder beim Tippen auf die obere Leiste). Ist `build` größer als die laufende Version, lädt er `organizer.bin`, prüft die MD5-Summe und startet neu. Bestätigt sich die neue Version nicht (erfolgreiches Laden der Termine), wird automatisch die alte gestartet und dieser Build gesperrt.

**Wichtig:** Die Firmware enthält keine persönlichen Daten. Script-URL und Token werden im Setup-Portal eingegeben und liegen nur im ESP32. Nichts Geheimes in `config.h` eintragen.

Build-Einstellungen in `platformio.ini` entsprechen der Arduino IDE: ESP32S3 Dev Module, USB CDC On Boot, 16 MB, Partition „16M Flash (3MB APP/9.9MB FATFS)“, OPI PSRAM.
