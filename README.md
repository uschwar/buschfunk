# Buschfunk

**Krisensicherer Nachrichten-Melder für drei Haushalte – ohne Internet, ohne Mobilfunk, ohne Stromnetz.**

Drei kleine Funkgeräte (Heltec WiFi LoRa 32 V2) stehen in drei Häusern, zum Beispiel *Eigenhaus*,
*Elternhaus* und *Bruderhaus*. Wer etwas mitteilen will, tippt es auf einer Tastatur und drückt
Enter. In den anderen beiden Häusern piept es, und die Nachricht läuft so lange durch das Display,
bis jemand die Taste am Gerät drückt. Der Absender sieht, bei wem die Nachricht angekommen ist und
wer sie gelesen hat.

```
   Eigenhaus                     Elternhaus                    Bruderhaus
 ┌────────────┐                ┌────────────┐                ┌────────────┐
 │ ▓▓ OLED ▓▓ │   LoRa-Funk    │ ▓▓ OLED ▓▓ │   über das     │ ▓▓ OLED ▓▓ │
 │  Heltec V2 │◄──────────────►│  Heltec V2 │◄─ MeshCore- ──►│  Heltec V2 │
 │  + Summer  │    direkt      │  + Summer  │  Community-Netz│  + Summer  │
 └─────┬──────┘                └────────────┘   (Repeater)   └─────┬──────┘
       │ Bluetooth                                                 │ Bluetooth
   Tastatur                                                     Handy
```

## Was das System kann

| | |
|---|---|
| **Schreiben** | Bluetooth-Tastatur (BLE, Schweizer Belegung) · Handy per Bluetooth · PC per USB-Kabel · Schnellnachrichten per Taste am Gerät (ganz ohne Zubehör) · optional Kabel-Minitastatur „CardKB“ |
| **Empfangen** | braucht nichts ausser dem Gerät: Summer + Laufschrift im Display, bis die Taste gedrückt wird |
| **Rückmeldung** | „zugestellt ✓“ und „gelesen ✓✓“ je Haus; automatische Wiederholung, wenn keine Bestätigung kommt |
| **Reichweite** | direkt von Haus zu Haus **und** über die Repeater des [MeshCore](https://github.com/meshcore-dev/MeshCore)-Community-Netzes – auch wenn ein Haus viel weiter weg ist, als der eigene Funk reicht |
| **Privat** | eigener verschlüsselter Kanal; die Community-Repeater leiten weiter, können aber nicht mitlesen |
| **Robust** | läuft dauerhaft, startet sich bei Hängern selbst neu, unquittierte Nachrichten überstehen einen Stromausfall, optionaler Akku als Notstrom |

## In einem Abend zum laufenden System

1. **Einkaufen und zusammenstecken** → [docs/AUFBAU.md](docs/AUFBAU.md) (Teileliste, zwei Drähte für den Summer)
2. **Einstellen und flashen** (unter Linux Schritt für Schritt: [docs/LINUX.md](docs/LINUX.md)) – in `firmware/src/` die Datei `household.example.h` nach `household.h`
   kopieren, Passwort und Namen eintragen, dann für jedes Gerät:

   ```bash
   pio run -d firmware -e house1 -t upload
   ```

   ```bash
   pio run -d firmware -e house2 -t upload
   ```

   ```bash
   pio run -d firmware -e house3 -t upload
   ```

   (Das gilt für den Heltec **V2**. Für V3: `house1_v3` …, für V4: `house1_v4` …)
3. **Testen** – alle drei Geräte nebeneinander: auf einem lang die Taste drücken, Schnellnachricht
   senden, die anderen beiden piepen. → Checkliste in [docs/AUFBAU.md](docs/AUFBAU.md#5-inbetriebnahme)
4. **Aufstellen und Reichweite prüfen** – Menü → *Reichweitentest*.
   → [docs/COMMUNITY-NETZ.md](docs/COMMUNITY-NETZ.md), falls ein Haus nicht direkt erreichbar ist
5. **Bedienungszettel ausdrucken** und neben jedes Gerät legen → [docs/BEDIENUNG.md](docs/BEDIENUNG.md)

## Dokumentation

| Dokument | Für wen | Inhalt |
|---|---|---|
| [docs/BEDIENUNG.md](docs/BEDIENUNG.md) | alle im Haus | Bedienung in einfachen Worten, zum Ausdrucken |
| [docs/AUFBAU.md](docs/AUFBAU.md) | Bastler:in | Teileliste, Verdrahtung, Flashen, Inbetriebnahme, Fehlersuche |
| [docs/LINUX.md](docs/LINUX.md) | Bastler:in | Erste Schritte unter Linux: Werkzeuge installieren, USB-Zugriff, flashen, Monitor |
| [docs/COMMUNITY-NETZ.md](docs/COMMUNITY-NETZ.md) | Bastler:in | MeshCore-Netz mitbenutzen, Region/Scope, eigener Repeater, Regeln |
| [docs/ARCHITEKTUR.md](docs/ARCHITEKTUR.md) | Technikinteressierte | Aufbau des Systems und Begründung der Entscheidungen |
| [docs/TECHNIK.md](docs/TECHNIK.md) | Entwickler:in | Paketformate, Befehle, Quelltext-Übersicht, Tests |
| [docs/ANNAHMEN.md](docs/ANNAHMEN.md) | alle | getroffene Annahmen, Grenzen, was getestet ist und was nicht |

## Ordner

```
firmware/            PlatformIO-Projekt (die Software für die Geräte)
  src/               gerätespezifischer Code: Funk, Display, Bluetooth, Befehle
  lib/bfcore/        Logik ohne Hardware-Bezug (Nachrichten, Tastaturbelegung) – auf dem PC getestet
  lib/ed25519/       von MeshCore benötigte Krypto-Bibliothek
  test/host/         PC-Tests der Logik
docs/                Dokumentation
docs/app/            Bedienseite fürs Handy (Web Bluetooth) und für die Einrichtung per USB
.github/workflows/   automatischer Build: Tests + fertige Firmware-Dateien
```

## Ehrlicher Hinweis zum Stand

Die Firmware wird automatisch für Heltec V2, V3 und V4 gebaut, und die Nachrichtenlogik ist mit
PC-Tests abgesichert. Auf einem Heltec V2 hat der Besitzer Aufspielen, Start, Anzeige und Senden
mit Zustell- und Lesebestätigung bestätigt; alles Weitere (Tastatur, Handy, Summer, Reichweite,
Repeater, V3/V4) ist noch nicht erprobt. Was das bedeutet und worauf zu achten ist, steht in
[docs/ANNAHMEN.md](docs/ANNAHMEN.md#1-stand-der-erprobung).

Ein Funksystem auf freien Frequenzen kann den Notruf und die Notfalltreffpunkte der Gemeinden
nicht ersetzen. Es erreicht nur die eigene Familie – als zusätzliche Möglichkeit, sich zu verständigen.

## Lizenz und Dank

Der Buschfunk-Code steht unter der MIT-Lizenz (siehe [LICENSE](LICENSE)). Er baut auf
[MeshCore](https://github.com/meshcore-dev/MeshCore) (MIT), [RadioLib](https://github.com/jgromes/RadioLib),
[NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino) und [U8g2](https://github.com/olikraus/u8g2) auf.
