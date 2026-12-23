# Buschfunk

**Netzunabhängiger Nachrichten-Melder für drei Haushalte – ohne Internet, ohne Mobilfunk, ohne Stromnetz.**

![Buschfunk-Gerät im Holzgehäuse: Display, rote und grüne Taste, Antenne, vorne die Schalllöcher, rechts der Schalter](docs/img/geraet.jpg)

In drei Häusern steht je ein kleines Funkgerät (Heltec WiFi LoRa 32 V2). Wer etwas mitteilen will,
tippt und drückt Enter. Bei den anderen piept es, und der Text läuft durchs Display, bis jemand die
Taste drückt. Der Absender sieht je Haus „da ✓“ und „gelesen ✓✓“.

Gebaut für Leute, die mit Technik nichts am Hut haben: zwei Tasten, eine grüne und eine rote.

## Was es kann

- **Schreiben:** Bluetooth-Tastatur, Handy oder PC – oder ganz ohne Zubehör: fertige Vorlagen per Taste.
- **Empfangen:** Summer und Laufschrift, bis jemand quittiert. Überhören ist schwierig.
- **Rückmeldung:** „da ✓“ und „gelesen ✓✓“ je Haus; ohne Bestätigung wird wiederholt.
- **Reichweite:** direkt von Haus zu Haus oder über die Repeater des
  [MeshCore](https://github.com/meshcore-dev/MeshCore)-Community-Netzes.
- **Privat:** eigener verschlüsselter Kanal. Repeater leiten weiter, lesen aber nicht mit.
- **Robust:** Dauerbetrieb, Neustart bei Hängern, Akku für den Stromausfall.
- **Frequenzkorrektur:** Der Quarz des Heltec V2 liegt gern 20 kHz daneben – dann hört ihn kein
  Repeater. Das Gerät misst die Abweichung und schlägt die Korrektur vor
  ([Frequenzabgleich](docs/COMMUNITY-NETZ.md#frequenzabgleich)).
- **Holzgehäuse:** 81 × 50 × 30 mm für die CNC-Fräse, mit STL- und STEP-Dateien
  ([Gehäuse](docs/GEHAEUSE.md)).

## Loslegen

1. **Teile besorgen und verdrahten** → [docs/AUFBAU.md](docs/AUFBAU.md)
2. **Einstellen und flashen:** in `firmware/src/` die Datei `household.example.h` nach `household.h`
   kopieren, Passwort und Namen eintragen, dann je Gerät:

   ```bash
   pio run -d firmware -e house1 -t upload
   ```

   Dasselbe mit `house2` und `house3` (V3: `house1_v3` …, V4: `house1_v4` …).
   Schritt für Schritt unter Linux: [docs/LINUX.md](docs/LINUX.md)
3. **Testen:** alle drei nebeneinander, auf einem Rot und dann Grün drücken – die anderen piepen.
   Checkliste: [docs/AUFBAU.md](docs/AUFBAU.md#5-inbetriebnahme)
4. **Aufstellen und Reichweite prüfen:** Rot → *Mehr ...* → *Reichweitentest*. Reicht es nicht
   direkt: [docs/COMMUNITY-NETZ.md](docs/COMMUNITY-NETZ.md)
5. **[Bedienungszettel](docs/BEDIENUNG.md) ausdrucken** und neben jedes Gerät legen.

## Dokumentation

| Dokument | Inhalt |
|---|---|
| [BEDIENUNG](docs/BEDIENUNG.md) | Bedienung in einfachen Worten, zum Ausdrucken |
| [AUFBAU](docs/AUFBAU.md) | Teileliste, Verdrahtung, Flashen, Inbetriebnahme, Fehlersuche |
| [GEHAEUSE](docs/GEHAEUSE.md) | Holzgehäuse: Masse, Fräsabläufe, Zusammenbau |
| [LINUX](docs/LINUX.md) | Werkzeuge installieren, USB-Zugriff, flashen |
| [COMMUNITY-NETZ](docs/COMMUNITY-NETZ.md) | MeshCore-Netz mitbenutzen, Region, Frequenzabgleich, eigener Repeater |
| [ARCHITEKTUR](docs/ARCHITEKTUR.md) | Aufbau des Systems und warum es so ist |
| [TECHNIK](docs/TECHNIK.md) | Paketformate, Befehle, Quelltext, Tests |

## Stand

Erprobt auf dem Heltec V2: Aufspielen, Anzeige, Senden mit Zustell- und Lesebestätigung,
Bluetooth-Tastatur, Summer, Frequenzkorrektur und die Weiterleitung über einen eigenen Repeater.
Noch nicht erprobt: Handy-Kopplung, Reichweite zwischen den Häusern, fremde Community-Repeater,
Dauerbetrieb, V3 und V4.

Der Buschfunk ersetzt weder den Notruf noch die Notfalltreffpunkte der Gemeinden. Er erreicht nur
die eigene Familie.

## Lizenz und Dank

MIT-Lizenz, siehe [LICENSE](LICENSE). Der Buschfunk baut auf
[MeshCore](https://github.com/meshcore-dev/MeshCore), [RadioLib](https://github.com/jgromes/RadioLib),
[NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino) und [U8g2](https://github.com/olikraus/u8g2) auf.
