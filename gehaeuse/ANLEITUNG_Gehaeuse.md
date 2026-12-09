# Organizer-Gehäuse – Druck und Montage

Drei Teile für das 4"-Display ES3C40P:

| Datei | Teil | Druck |
|---|---|---|
| `1_frontrahmen.stl` | Rahmen mit Bildschirmfenster | Vorderseite nach unten, ohne Stützen |
| `2_rueckdeckel.stl` | Deckel mit Distanzrohren | Außenseite nach unten, ohne Stützen |
| `3_staender.stl` | Tischständer mit Sensorkammer | auf der Unterseite, ohne Stützen |

Alle Dateien sind schon richtig herum ausgerichtet.
Gehäuse außen: 117,7 × 66,5 × 21,9 mm. Mit Ständer ca. 110 × 72 mm Stellfläche und 74 mm hoch, Neigung 20°.

**Druckeinstellungen (Kobra X, 0,4-mm-Düse):** 0,2 mm Schicht, 3 Wände, 15 % Infill, PLA oder PETG.
Ständer gern mit 25 % Infill, dann steht er schwerer und kippt beim Tippen nicht.
Grobe Mengen: Rahmen ca. 25 g, Deckel ca. 18 g, Ständer ca. 60 g.

---

## Vor dem Druck bitte nachmessen

Ein paar Maße konnte ich nur aus Herstellerbildern ablesen. Miss sie mit dem Messschieber nach, bevor du druckst. Bei Abweichungen über 0,3 mm schick mir die Werte, dann passe ich das Modell an.

1. **Glas bis Platine:** Abstand von der Glasoberfläche bis zur Vorderseite der Platine. Das misst du an einem Ende, wo die Platine übersteht. Angenommen: **4,9 mm**.
2. **Bohrungen:** Mitte der Befestigungslöcher zur nächsten kurzen Kante und zur langen Kante. Angenommen: **5,0 mm** und **4,5 mm**. Den Lochdurchmesser brauche ich ebenfalls.
3. **Glas mittig?** Abstand Glaskante zur Platinenkante an beiden kurzen Enden. Angenommen: beide gleich, ca. **8,8 mm**.

---

## Teile, die du brauchst

- 4× Einschmelz-Gewindehülse M3, Länge höchstens 4,5 mm (Loch im CAD: Ø 4,0 mm)
- 4× Zylinderkopfschraube M3 × 16 (DIN 912)
- 4-poliges Kabel mit 1,25-mm-Stecker (MX1.25) vom I2C-Anschluss des Boards zum SHT31-D, ca. 20 cm
- Optional: 3–4 Gummifüße Ø 10 mm (Mulden sind im Ständer)

---

## Montage

1. **Gewindehülsen** mit dem Lötkolben in die 4 Dome im Frontrahmen einschmelzen. Bündig mit der Domoberkante, nicht tiefer.
2. **Display einsetzen:** mit dem Glas nach vorne von hinten in den Rahmen legen. Die **USB-C-Buchse** kommt auf die Seite mit dem Ausschnitt, von vorne gesehen rechts. Die Buchse gleitet dabei durch den nach hinten offenen Schlitz.
3. **Sensorkabel** am I2C-Anschluss (obere Kante, Rückseite) einstecken und durch das große Loch im Deckel nach außen führen. Das Loch ist von hinten gesehen rechts oben.
4. **Deckel aufsetzen:** Die Zunge füllt den USB-Schlitz über dem Stecker. Mit 4× M3 × 16 festschrauben. Die Distanzrohre drücken die Platine dabei gegen die Front. Nur leicht anziehen.
5. **Sensor:** SHT31-D von unten mit doppelseitigem Klebeband an die Decke der Kammer im Ständer kleben. Die Kammer ist von vorne gesehen links hinten und unten offen. Das Kabel führst du durch das kleine Loch im Kammerdach nach oben und an der Rückseite der Stütze entlang zum Deckel.
6. Gehäuse in den Ständer stellen. Die untere Kante liegt hinter der vorderen Lippe, der Deckel lehnt an der Stütze.

**RESET/BOOT:** Die zwei kleinen Löcher im Deckel neben dem USB-Anschluss. Mit einer aufgebogenen Büroklammer drücken.

**Bild steht auf dem Kopf?** In `config.h` `DISPLAY_ROTATION` zwischen 1 und 3 umstellen (dann ggf. `TOUCH_ROTATION` anpassen).

**Temperatur:** Der Sensor sitzt jetzt getrennt vom Board. `TEMP_OFFSET` kannst du wahrscheinlich bei 0 lassen. Vergleich ihn trotzdem einmal mit einem anderen Thermometer.

---

## Dateien

- `stl/` – Druckdateien
- `Organizer_Baugruppe.step` – alles zusammengebaut, für jedes CAD-Programm
- `quelle/organizer_gehaeuse.py` – parametrisches Modell (CadQuery), alle Maße oben im Parameterblock
- `bilder/` – Vorschaubilder
