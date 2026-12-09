# Organizer – Anleitung

4"-Display ES3C40P (ESP32-S3) mit Google Kalender, Google Tasks und Raumklima (SHT31-D).

Inhalt dieses Ordners:

- `Organizer/` – der Arduino-Sketch (diesen Ordner in der Arduino-Software öffnen)
- `google-script/Code.gs` – das Script für dein Google-Konto

---

## Schritt 1: Sensor anschließen

| SHT31-D | Board |
|---|---|
| VIN | 3,3 V |
| GND | GND |
| SDA | IO16 |
| SCL | IO15 |

Der Sensor ist optional. Ohne Sensor läuft alles, nur die Klima-Anzeige fehlt.

---

## Schritt 2: Google-Script einrichten (ca. 5 Minuten)

1. Am PC **script.google.com** öffnen (mit dem Google-Konto deines Handys) → **Neues Projekt**.
2. Den Inhalt von `Code.gs` komplett einfügen (den vorhandenen Code ersetzen).
3. Oben in `Code.gs` bei `TOKEN` ein eigenes geheimes Wort eintragen (nur Buchstaben und Ziffern, mindestens 16 Zeichen), z. B. `Kobra7Organizer2026xy`.
4. Links bei **Dienste** auf das **+** klicken → **Google Tasks API** auswählen → **Hinzufügen**.
5. Links auf das Zahnrad (**Projekteinstellungen**) → Zeitzone **(GMT+01:00) Berlin** wählen.
6. Zurück im Editor oben die Funktion **test** auswählen → **Ausführen**.
   Google fragt nach Berechtigungen → **Zugriff erlauben**. Falls „Google hat diese App nicht überprüft“ erscheint: **Erweitert** → **Zu Projekt wechseln (unsicher)**. Das ist dein eigenes Script.
   Im Protokoll sollten jetzt deine Termine und Aufgaben stehen.
7. Oben rechts **Bereitstellen** → **Neue Bereitstellung** → Typ **Web-App**:
   - Ausführen als: **Ich**
   - Zugriff: **Jeder**
   → **Bereitstellen** → die **Web-App-URL** kopieren (endet auf `/exec`).

Test: Öffne im Browser `DEINE-URL?token=DEIN-WORT`. Es sollte Text mit `"ok":true` erscheinen.

> Änderst du später etwas am Script, musst du es neu bereitstellen: **Bereitstellen → Bereitstellungen verwalten → Bearbeiten (Stift) → Version: Neue Version**. Die URL bleibt dann gleich.

---

## Schritt 3: Arduino-Software vorbereiten

**Board-Paket:** Werkzeuge → Board → Boardverwalter → **esp32 von Espressif Systems**, Version **3.x** installieren (getestet mit 3.2.0).

**Bibliotheken:** Sketch → Bibliothek einbinden → Bibliotheken verwalten:

- **LovyanGFX** (von lovyan03)
- **ArduinoJson** (von Benoit Blanchon), Version 7
- **WiFiManager** (von tzapu)

**Board-Einstellungen** unter „Werkzeuge“:

| Einstellung | Wert |
|---|---|
| Board | ESP32S3 Dev Module |
| USB CDC On Boot | Enabled |
| Flash Size | 16MB (128Mb) |
| Partition Scheme | **16M Flash (3MB APP/9.9MB FATFS)** (wichtig für Updates) |
| PSRAM | OPI PSRAM |

---

## Schritt 4: Hochladen (einmalig per USB)

1. `Organizer/Organizer.ino` öffnen. Die anderen Dateien öffnen sich als Tabs.
2. Board per USB-C anschließen, Port wählen und **Hochladen**.
   Falls der Upload nicht startet: **BOOT**-Taste gedrückt halten, kurz **RESET** drücken, BOOT loslassen und noch einmal hochladen.

Danach sind keine USB-Uploads mehr nötig. Neue Versionen kommen über das Internet (Schritt 7).

---

## Schritt 5: Erster Start

1. **Farbtest:** Der Organizer zeigt drei Felder ROT, GRÜN, BLAU.
   - Hintergrund hell, Farben wie ein Negativ → in `config.h` `DISPLAY_INVERT` auf `false`
   - Rot und Blau vertauscht → `DISPLAY_BGR` auf `true`
2. **Einstellungen:** Beim ersten Start (oder wenn du während des Farbtests den Bildschirm berührst) öffnet der Organizer das WLAN **Organizer-Setup**. Mit dem Handy verbinden. Es öffnet sich eine Seite (sonst im Browser `192.168.4.1`) → **Configure WiFi**:
   - dein WLAN wählen und das Passwort eingeben
   - **Google-Script-URL** (endet auf `/exec`) und **geheimes Wort** (TOKEN aus Code.gs) eintragen
   - GitHub-Token leer lassen (nur nötig bei privatem Repository)
   - **Save**
   Alles bleibt nur auf dem Gerät gespeichert, nicht im Programm.
3. Danach holt er die Uhrzeit und deine Termine.

---

## Schritt 5b: Lautsprecher (Erinnerungston)

- Einen kleinen Lautsprecher (4–8 Ω, 1–2 W) an den Anschluss **SPEAK** auf der Rückseite stecken (1,25-mm-Stecker, 2-polig).
- **Test:** Auf der Seite „Heute“ auf die große Uhr tippen. Dann ertönt der Erinnerungsklang.
- 15 Minuten vor jedem Termin (nicht bei ganztägigen) erscheint ein Hinweis im Vollbild und der Klang ertönt. Zum Terminbeginn kommt ein kurzer zweiter Ton. Tippen schließt den Hinweis.
- Beim Abhaken einer Aufgabe gibt es ein kurzes „Pling“.
- Nachts (22–7 Uhr) bleibt es still, der Hinweis erscheint trotzdem.
- Alles einstellbar in `config.h`: `SOUND_VOLUME`, `REMIND_MINUTES`, `REMIND_AT_START`, `SOUND_TASK_DONE`, `SOUND_NIGHT_MUTE`.
- Bleibt es still: Im Seriellen Monitor steht beim Start „Audio bereit“ oder „ES8311 nicht gefunden“.

---

## Schritt 6: Spotify verbinden (optional)

Auf der Seite **Musik** siehst du, was gerade läuft (mit Cover), und kannst Zurück / Play-Pause / Weiter / Lautstärke steuern. Die Musik selbst spielt weiter auf deinem Handy, PC oder Lautsprecher. Der Organizer ist die Fernbedienung.

**Voraussetzung:** Spotify **Premium**. Ohne Premium kann man keine eigene Spotify-App anlegen und nicht steuern.

1. **developer.spotify.com/dashboard** öffnen, mit deinem Spotify-Konto anmelden → **Create app**:
   - App name: `Organizer`, Description: `Mein Schreibtisch-Display`
   - **Redirect URI:** deine Web-App-URL aus Schritt 2 (die mit `/exec` am Ende) → **Add**
   - Bei „Which API/SDKs are you planning to use?“ **Web API** ankreuzen → Bedingungen akzeptieren → **Save**
2. In der App auf **Settings**: **Client ID** kopieren und bei **View client secret** das **Client Secret** kopieren.
3. In `Code.gs` oben eintragen:
   ```js
   const SPOTIFY_CLIENT_ID     = 'deine Client ID';
   const SPOTIFY_CLIENT_SECRET = 'dein Client Secret';
   const SPOTIFY_REDIRECT      = 'https://script.google.com/macros/s/.../exec';
   ```
   Speichern, dann **neu bereitstellen**: Bereitstellen → Bereitstellungen verwalten → Stift → Version: **Neue Version** → Bereitstellen.
4. Im Editor oben die Funktion **spotifyLogin** auswählen → **Ausführen**. Google fragt evtl. nochmal nach Berechtigungen (für Verbindungen nach außen) → erlauben.
5. Im **Ausführungsprotokoll** steht ein langer Link. Den im Browser öffnen → bei Spotify **Zustimmen**.
   Es erscheint „Spotify ist verbunden ✓“.
6. Fertig. Am Organizer auf **Musik** tippen. Läuft Musik, erscheint auch auf den anderen Seiten ein grüner Punkt am Reiter „Musik“.

Die geheimen Spotify-Daten bleiben in deinem Google-Script. Der Organizer bekommt nur ein Zugangs-Token, das jede Stunde abläuft.

---

## Schritt 7: Updates aus dem Internet

Neue Versionen liegen im GitHub-Repository **luggalugi-jpg/organizer** im Ordner `firmware/`.
Der Organizer schaut **2 Minuten nach dem Start und danach alle 3 Stunden** nach, ob es eine neuere Version gibt, und installiert sie selbst. Dabei erscheint ein Fortschrittsbalken, danach startet er neu. Unten erscheint kurz „Aktualisiert auf Version …“.

- **Sofort prüfen:** auf die obere Leiste tippen. Er lädt Termine neu und meldet unten den Update-Stand.
- **Sicherheitsnetz:** Eine neue Version muss nach dem Neustart einmal erfolgreich Termine laden. Stürzt sie vorher ab, startet automatisch wieder die alte Version, und das fehlerhafte Update wird gesperrt.
- Die Version steht beim Start unter „Organizer“.

---

## Bedienung

- **Unten:** zwischen **Heute**, **To-dos**, **Woche** und **Musik** wechseln. Nochmal auf denselben Reiter tippen springt nach oben.
- **Aufgaben / Woche:** mit dem Finger hoch- und runterwischen.
- **Aufgabe erledigt:** auf das Kästchen tippen. Du hast 4 Sekunden, um es durch nochmaliges Tippen rückgängig zu machen. Danach wird die Aufgabe auch auf dem Handy abgehakt.
- **Sofort aktualisieren:** auf die obere Leiste tippen. Sonst lädt er alle 5 Minuten neu.
- **Punkt oben rechts:** grün = aktuell, orange = lädt, rot = Fehler, grau = kein WLAN.
- Von 22 bis 7 Uhr wird das Display gedimmt (einstellbar in `config.h`).

---

## Wenn etwas nicht passt

| Problem | Lösung |
|---|---|
| Touch reagiert an der falschen Stelle | In `config.h` `TOUCH_ROTATION` nacheinander auf 0 bis 7 setzen. Mit `TOUCH_DEBUG 1` siehst du einen roten Punkt, wo die Berührung erkannt wird. |
| Bild steht auf dem Kopf | `DISPLAY_ROTATION` von 1 auf 3 ändern (dann ggf. auch `TOUCH_ROTATION` anpassen). |
| „Token falsch“ | Das geheime Wort im Setup-Portal und `TOKEN` in `Code.gs` müssen exakt gleich sein. Nach Änderung am Script neu bereitstellen. |
| „Google-Script nicht erreichbar“ | URL prüfen (muss auf `/exec` enden) und im Browser testen, siehe Schritt 2. |
| Temperatur zu hoch | Das Board wärmt den Sensor. Sensor etwas abseits montieren oder `TEMP_OFFSET` anpassen (z. B. `-1.5f`). |
| Falsche Kalender | In `Code.gs` bei `CALENDAR_IDS` gezielt Kalender eintragen. |
| Kein Ton | Lautsprecher am Anschluss SPEAK? Im Seriellen Monitor auf „Audio bereit“ achten. `SOUND_VOLUME` erhöhen. |
| Spotify: „Steuern braucht Spotify Premium“ | Die Steuerung geht nur mit Premium. |
| Spotify: „Kein aktives Spotify-Gerät“ | Erst auf Handy/PC kurz etwas abspielen, dann kann der Organizer übernehmen. |

Für Fehlersuche: Werkzeuge → Serieller Monitor (115200 Baud).
