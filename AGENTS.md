# AGENTS.md – Einstieg für KI-Assistenten

Dieses Dokument bringt dich in wenigen Minuten auf den Stand. Für Menschen ist `README.md` der
Einstieg.

## Worum es geht

**Buschfunk** ist ein krisensicherer Nachrichten-Melder für drei Haushalte (Beispielnamen:
Eigenhaus, Elternhaus, Bruderhaus) in der Schweiz. Drei Heltec-LoRa-Boards stehen dauerhaft
eingeschaltet in den Häusern. Wer etwas mitteilen will, tippt auf einer Bluetooth-Tastatur und
drückt Enter. Bei den anderen piept es, und der Text läuft durchs Display, bis jemand die Taste am
Gerät drückt. Der Absender sieht je Haus „da ✓“ und „gelesen ✓✓“.

Die Benutzer sind **keine Techniker**. Einfachheit und Robustheit gehen vor Funktionsumfang.

## Wichtigster Vorbehalt

**Du kannst nichts auf Hardware prüfen – nur der Besitzer kann das.** Geprüft ist: Die Firmware
übersetzt für alle Boards (CI), und die Logik besteht alle PC-Prüfungen. Vom Besitzer auf Heltec V2
bestätigt sind bisher Aufspielen, Start, Anzeige und Senden mit Zustell- und Lesebestätigung.
Alles andere (Bluetooth-Tastatur, Handy, Summer, Speicher über Stromausfall, Reichweite, Repeater,
Dauerbetrieb, V3/V4) ist ungeprüft. Behaupte nie mehr, als in `docs/ANNAHMEN.md` (Abschnitt
„Stand der Erprobung“) steht, und trage dort jede Rückmeldung des Besitzers nach.

Änderungen an der Anzeige lassen sich hier nicht ansehen. Rechne die Pixel nach (Display 128×64,
`FONT_SMALL` = 6×10, `FONT_TINY` = 5×7) und bitte den Besitzer um ein Foto.

## Hardware

| | Heltec WiFi LoRa 32 **V2** (Zielboard, vorhanden) | V3 / V4 (mögliche Nachkäufe) |
|---|---|---|
| Prozessor / Funkchip | ESP32 / SX1276 | ESP32-S3 / SX1262 |
| USB | Micro-USB über CP2102 | USB-C |
| OLED SDA / SCL / Reset | 4 / 15 / 16 | 17 / 18 / 21 |
| Summer (passiver Piezo) | GPIO 17 | GPIO 4 |
| Taster optional | GPIO 23 | GPIO 6 |
| CardKB SDA / SCL | 33 / 32 | 41 / 42 |
| LED | 25 | 35 |
| Akkumessung | abgeschaltet (V2.0 und V2.1 unterscheiden sich) | an |

Beim V2 nichts an GPIO 12 und 2 hängen (Strapping-Pins). Beim V4 sind 2, 5, 7, 46 vom
Sendeverstärker belegt. Pins stehen je Board in `firmware/platformio.ini`.

## Aufbau des Repositorys

```
firmware/platformio.ini     Build-Varianten, festgeschriebene Bibliotheksversionen, Pins
firmware/lib/bfcore/        Logik OHNE Hardware (Text, Tastaturbelegung, Paketformat, Zustelllogik)
firmware/src/               Hardware-Teil: main, BuschMesh (MeshCore), Ui, Buzzer, BleLink,
                            Console, CardKb, Settings, Recording (Aufzeichnungsdatei);
                            household.example.h = Vorlage; repeater_config.h = Repeater-Variante
firmware/test/host/         PC-Tests für bfcore
firmware/tools/merge_bin.py erzeugt die Ein-Datei-Firmware buschfunk-<env>.bin
firmware/tools/70-buschfunk.rules  udev-Regeln (Linux-Host, nicht im Container)
firmware/tools/bfcmd.py     Befehle an ein Gerät am USB senden und Antwort lesen; --fetch holt
                            Aufzeichnungen nach logs/ (nur Python-Standard)
docs/                       Dokumentation (deutsch), docs/app/ = Web-App fürs Handy;
                            docs/LINUX.md = Erste Schritte am Linux-Rechner
.github/workflows/build.yml CI: PC-Tests + Firmware für heltec_v2, heltec_v3, heltec_v4, house1,
                            repeater_v2
logs/                       Mitschnitte und Aufzeichnungen (in .gitignore, nicht einchecken)
```

`firmware/src/household.h` (Passwort, Namen) ist absichtlich in `.gitignore` – nie einchecken.

Architektur in einem Satz: eigene Firmware, die **MeshCore als Bibliothek** nutzt, mit einem
privaten Gruppenkanal; Textnachrichten sind normale MeshCore-Kanalnachrichten, Bestätigungen und
Reichweitentest sind eigene `GRP_DATA`-Pakete (Datentyp `0xFFB5`). Einzelheiten:
`docs/ARCHITEKTUR.md` (warum) und `docs/TECHNIK.md` (wie, inkl. Paketformate und Befehle).

## Bauen und Testen

PC-Tests (laufen überall, brauchen nur `g++`; Ergebnis muss `0 failed` sein):

```bash
bash firmware/test/host/run.sh
```

Es gibt kein Testframework. Einen einzelnen Block testen: in `main()` am Ende von
`firmware/test/host/test_core.cpp` die übrigen `testXxx()`-Aufrufe vorübergehend auskommentieren.
`run.sh` baut mit `-fsanitize=address,undefined` – Speicherfehler zeigen sich als Abbruch mit
Bericht, nicht als `FAIL`-Zeile.

Firmware (dieselben Varianten wie die CI):

```bash
pio run -d firmware -e heltec_v2 -e heltec_v3 -e heltec_v4 -e house1 -e repeater_v2
```

`repeater_v*` übersetzt keinen eigenen Quelltext, sondern MeshCores `simple_repeater`
(`BUILD_EXAMPLE`, siehe `docs/TECHNIK.md`, „Repeater-Variante“).

Wo kein `pio` installiert ist, geht es in einem venv (Python ≥ 3.8):
`python3 -m venv <dir> && <dir>/bin/pip install platformio`, dann `<dir>/bin/pio run …`. Der erste
Lauf lädt die Werkzeuge (~2–3 min je Board), danach etwa eine Minute.

**In der Cloud-Sandbox funktioniert `pio run` nicht:** Die PlatformIO-Registry ist dort per
Netzwerkrichtlinie gesperrt (HTTP 403). Nicht umgehen. Stattdessen pushen und den GitHub-Actions-
Lauf auswerten (`mcp__github__actions_*`, `get_job_logs`). Ein Lauf dauert rund vier Minuten.
Die CI setzt `SCONSFLAGS=-k`, damit das Protokoll alle Fehler auf einmal zeigt. In einem lokalen
Devcontainer mit Netz baut `pio` dagegen direkt.

Nach jeder Code-Änderung: PC-Tests, dann alle Firmware-Varianten der CI bauen (lokal oder CI).
Erst wenn alle grün sind, „baut“ sagen. Der Build setzt `-w` – Warnungen sieht man nicht.

## Regeln für Änderungen

- **Logik gehört nach `lib/bfcore/`** und bekommt Tests in `test/host/test_core.cpp`. `bfcore`
  darf nur die C++-Standardbibliothek verwenden (kein Arduino, kein MeshCore).
- **Sprache:** Der **Quelltext ist englisch** – Bezeichner, Kommentare, Dateinamen, Build-Varianten,
  Makro- und Einstellungsnamen, CI-Schritte, auch in `test/`, `tools/` und im Skriptteil von
  `docs/app/`. **Deutsch** bleiben Doku, Commit-Meldungen und alles, was der Benutzer sieht:
  Display- und Menütexte, Ausgaben auf USB-Konsole und Handy, die `/befehle` und die
  Bedienoberfläche der Web-App. Deutsch in **Schweizer Schreibweise (kein ß)**, echte Umlaute,
  kein „ae/oe/ue“. Deutsche Zeichenketten im Code sind also in Ordnung, deutsche Kommentare nicht.
- **Alte Namen:** `Settings.cpp` liest eine vorhandene `haushalt.h` und die früheren deutschen
  Makronamen (`BF_KANAL_PASSWORT` …) weiter. Diese Zuordnung nicht entfernen – der Besitzer hat
  seine Datei womöglich noch unter dem alten Namen.
- **Doku mitziehen:** Ändert sich Verhalten, Pin, Befehl oder Vorgabewert, dann im selben Zug
  `docs/BEDIENUNG.md` (Laien), `docs/AUFBAU.md`, `docs/TECHNIK.md` und ggf. `docs/ANNAHMEN.md`
  anpassen. `BEDIENUNG.md` wird ausgedruckt neben die Geräte gelegt – einfache Worte, keine
  Fachbegriffe.
- **Annahmen statt Rückfragen:** Der Besitzer möchte, dass bei offenen Fragen eine vernünftige
  Annahme getroffen, in `docs/ANNAHMEN.md` festgehalten und umgesetzt wird.
- **Versionen bleiben festgeschrieben** (`platformio.ini`): MeshCore 1.18.0 (Commit `81dbae59`),
  RadioLib-Commit `6d893483`, NimBLE-Arduino 1.4.3, U8g2 2.36.18, `espressif32@6.11.0`
  (Arduino-ESP32 2.0.17).
  Ein Update von MeshCore betrifft nur `BuschMesh.*` und den Anfang von `main.cpp`.
- **Die Hauptschleife darf nie blockieren** (Wächter-Zeitgeber, 5 s). Blockierendes gehört in
  einen eigenen Task wie `bf_kbd` in `BleLink.cpp`. Flash (NVS) schreibt nur die Hauptschleife.
- **Zeitvergleiche immer mit `bf::elapsedMs(now, stamp)` / `bf::reached(now, due)`**
  (`bf_time.h`), nie `now - stamp`. `loop()` liest `millis()` einmal am Anfang; Ereignisse
  (Taste, BLE, Funk) stempeln später mit eigenem `millis()`. Ein nackter Vergleich läuft dann
  über und löst jede Zeitspanne sofort aus. Laufzeit in Sekunden: `node->uptimeS(now)` (zählt
  über den `millis()`-Überlauf nach 49,7 Tagen hinweg).
- **Kein fremder Verkehr wird weitergeleitet, keine Adverts gesendet.** Der Buschfunk ist Nutzer
  des Community-Netzes, kein Repeater. Sendezeit bleibt bei höchstens 10 %.
- Git: Arbeits-Branch und PR-Regeln gibt die jeweilige Sitzung vor; keinen Pull Request ohne
  ausdrücklichen Wunsch.

## Fehlersuche im Funknetz

Offene Hauptfrage (Stand siehe `docs/ANNAHMEN.md`): Direkt funktioniert der Funk, über die
Repeater des Community-Netzes (Raum Winterthur) kam bisher keine Antwort. Werkzeuge, die es
dafür gibt – vom Besitzer am Gerät auszuführen, Ausgaben auswerten:

| Werkzeug | Liefert | Code |
|---|---|---|
| **Aufzeichnung** (Menü *Aufzeichnung 60 Min.*, `/aufzeichnung start`) | 60 min in eine Datei auf dem Gerät: jedes Paket wie `/log`, Adverts mit Namen, Echo-Test jede Minute (mit/ohne Region), Direkt-Ping an die Häuser dazwischen, alle 10 min `/status` + `/diagnose`, am Ende Einschätzung | `bf_record.*`, `Recording.*`, `main.cpp` |
| `bfcmd.py PORT --fetch [Nr\|alle]` | holt Aufzeichnungen nach `logs/rec-<Gerät>-<Nr>.txt` | `tools/bfcmd.py` |
| `/status` | Pakete gehört / eigener Kanal / weitergereicht / Echos, letzte RSSI/SNR, eigene Kennung | `Console.cpp` |
| `/diagnose` | gehörte Häuser, direkt gehörte Stationen (Kennung, Name aus Adverts), Regionszählung | `bf_diag.*` |
| `/log an` | eine Zeile je Paket: Typ, Route, Region (eigene/fremde/keine), Pfad, RSSI, SNR, ECHO | `bf::describeRx/Tx` |
| `/echotest` | alle 30 s ein Testpaket, abwechselnd mit/ohne Region; Echo-Quote und Einschätzung | `bf_probe.*` |
| `/test` | Ping an die anderen Häuser, Antwort mit Stationszahl und SNR | `bf_node.cpp` |
| MeshCore-Ausgaben | `PLATFORMIO_BUILD_FLAGS="-D MESH_DEBUG=1 -D MESH_PACKET_LOGGING=1"` beim Bauen | MeshCore |

Am 28.11.2026 gestrichen (nie angesehen oder erledigt): Display-Bildschirme der Fehlersuche,
Region-Suche `/echotest regionen`, `/test dauernd`, Test-Funkprofil. Stand davor: Commit `f1712c5`.
Nicht ohne Not zurückholen – Auswertung gehört in die Aufzeichnung, nicht aufs Display.

Mitschnitt mit Zeitstempel: `pio device monitor -d firmware -f time -f log2file -f esp32_exception_decoder`.
Vom Besitzer am besten anfordern: eine **Aufzeichnung** am fraglichen Standort (Gerät hinstellen,
Menü → *Aufzeichnung 60 Min.*, danach einstecken) und von dort `bfcmd.py --fetch alle`; dazu die
Region-Einstellung aller Häuser.

Verhalten von MeshCore, das man dafür kennen muss (am Quelltext von `81dbae59` geprüft; die
Quellen liegen nach einem Build unter `firmware/.pio/libdeps/<env>/MeshCore/src`):

- Ablauf beim Empfang: `Dispatcher::checkRecv` → `logRx()` (sieht **jedes** Paket, auch
  Duplikate) → `Mesh::onRecvPacket` → für `GRP_TXT/GRP_DATA`: `wasSeen`-Prüfung **vor** dem
  Entschlüsseln → `searchChannelsByHash` → `onGroupDataRecv` → `routeRecvPacket` →
  `allowPacketForward`. Echos eigener Pakete kommen deshalb nur in `logRx` an.
- Paket-Hash = SHA-256 über Typ + Nutzlast (ohne Pfad). Wiederholungen tragen eine andere
  Versuchsnummer im Klartext, haben also einen anderen Hash und werden nicht verworfen.
- `allowPacketForward` wird auch für TRACE, ACK, PATH und Adverts aufgerufen – deshalb der
  Vergleich mit `_relay_candidate`.
- Repeater ohne passende Region verwerfen Pakete mit Transport-Code (`ROUTE_TYPE_TRANSPORT_FLOOD`).
  Der Echo-Test sendet deshalb abwechselnd mit und ohne Region.
- MeshCore verschlüsselt Kanalpakete **ohne Zufallsanteil**: gleicher Klartext = gleiches Paket =
  Duplikat für jeden Repeater. Darum trägt jedes Steuerpaket zwei Zufallsbyte (`CtrlMsg::nonce`,
  ausserhalb der Längenangabe) und jede Textwiederholung eine eigene Versuchsnummer. Neue
  Paketarten genauso einzigartig machen. Test dafür: `testNodeLostReceiptViaRepeater`.
- Sende-Bremse: `getAirtimeBudgetFactor() = 9` → 10 %, Topf über eine Stunde.

## Vorgabewerte (Schweiz)

| | |
|---|---|
| Funk | 869,618 MHz · 62,5 kHz · SF 8 · CR 4/8 (meshcore.ch, „EU/UK Narrow“) |
| Region / Scope | `ch` |
| Tastatur | `ch` (Schweizerdeutsch); auch `de`, `us` |
| Sendeleistung | V2 20 dBm · V3 22 dBm · V4 10 dBm + Verstärker |
| Zustellung | Bestätigung nach 1,5–5 s; Wiederholung nach 60/120/240 s; höchstens 4 Sendungen |

## Stolpersteine, die schon Zeit gekostet haben

- **C++-Standard:** Arduino-ESP32 2.x übersetzt als C++11. `platformio.ini` stellt per
  `build_unflags`/`build_flags` auf `gnu++17` um – nicht entfernen.
- **Bibliothekssuche:** `lib_ldf_mode = deep+` plus `SPI` und `Wire` in `lib_deps` sind nötig,
  sonst fehlt `SPI.h` in den Abhängigkeiten von MeshCore.
- **MeshCore-Variante:** `-D MC_VARIANT=<name>` und der Include-Pfad
  `$PROJECT_LIBDEPS_DIR/$PIOENV/MeshCore/variants/<name>` gehören zusammen.
- **NimBLE-Suche:** Nicht `stop()` im Scan-Rückruf aufrufen und kein `setMaxResults(0)` – das
  gibt in 1.4.3 das gerade gemeldete Gerät frei. Gesucht wird in 30-Sekunden-Abschnitten, damit
  die Ergebnisliste nicht über Wochen wächst.
- **Relais-Prüfung:** `allowPacketForward()` vergleicht den Paketzeiger mit dem zuletzt
  entschlüsselten Paket und prüft zusätzlich Typ und Kanalkennung. Beides beibehalten.
- **Zeitstempel:** Der höchste benutzte Zeitstempel liegt im Dauerspeicher (`lastts`), sonst
  würden gleiche Schnellnachrichten nach einem Neustart als Duplikat verworfen.
- **Funkparameter ändern:** `radio_driver.setParams()` versetzt den SX1276 in Bereitschaft, ohne den
  Empfang neu zu starten – das Gerät ist dann taub, bis es sendet. Immer über `setRadioParams()` in
  `main.cpp` gehen (ruft danach `resetAGC()` auf).
- **Display-Strom:** MeshCore lässt den Vext-Pin nach `board.begin()` unangetastet, und das
  Display läuft so. Nicht „verbessern“, ohne es auf Hardware zu prüfen.
- **Region:** Repeater leiten ein Paket mit Region nur weiter, wenn sie diese Region kennen, und
  Pakete ohne Region nur, wenn `*` nicht gesperrt ist (MeshCore `simple_repeater/MyMesh.cpp`,
  `onRecvPacket`/`allowPacketForward`). meshcore.ch sperrt `*` – in der Schweiz also immer `ch`,
  nie `/region aus` empfehlen. Im Ausland passt `ch` meist nicht; welche Region die Repeater
  dort tragen, steht in den Paketzeilen von `/log an` bzw. der Aufzeichnung.
- **Datenpartition:** Die Aufzeichnung nutzt LittleFS auf der Partition `spiffs` (formatiert beim
  ersten Start). Der MeshCore-Repeater nutzt dieselbe Partition mit SPIFFS. Beim Wechsel zwischen
  Haus- und Repeater-Firmware vorher `pio run -e … -t erase`.
- **Auslesen über USB:** Während `/aufzeichnung lesen` hält `appBroadcast` die USB-Ausgabe zurück,
  sonst mischen sich Zeilen in die Datei. Neue USB-Ausgaben ausserhalb von `appBroadcast` vermeiden.
- **Anker in der Doku:** Überschriften werden von anderen Dokumenten verlinkt
  (z. B. `#5-inbetriebnahme`, `#8-fehlersuche`, `#meshcore-oder-meshtastic`,
  `#warum-keine-usb-tastatur`, `#befehle`). Beim Umbenennen die Verweise mitziehen.

## Hintergrund

Ausgangspunkt war ein Report des Besitzers über Heltec V2, LoRa-Netze und Notfallkommunikation.
Daraus umgesetzt ist nur das Notfall-Textnetz für die Familie. Sensordaten, LoRaWAN/TTN, Gateways
und Amateurfunk gehören nicht zum Buschfunk. Was sich später ergänzen liesse, steht am Ende von
`docs/ANNAHMEN.md`.
