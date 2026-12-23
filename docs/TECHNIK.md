# Buschfunk – Technische Beschreibung

*Für alle, die am Code arbeiten oder genau wissen wollen, was über den Funk geht.*

## Inhalt

- [Bauen und Testen](#bauen-und-testen)
- [Quelltext-Übersicht](#quelltext-übersicht)
- [Funk und Paketformate](#funk-und-paketformate)
- [Zustelllogik](#zustelllogik)
- [Bluetooth](#bluetooth)
- [Befehle](#befehle)
- [Gespeicherte Daten](#gespeicherte-daten)
- [Anschlüsse](#anschlüsse)
- [Abhängigkeiten](#abhängigkeiten)

---

## Bauen und Testen

| Zweck | Befehl |
|---|---|
| Firmware bauen (V2, ohne `household.h`) | `pio run -d firmware -e heltec_v2` |
| Firmware bauen (V3 / V4) | `pio run -d firmware -e heltec_v3` bzw. `-e heltec_v4` |
| Gerät 1–3 mit `household.h` flashen (V2) | `pio run -d firmware -e house1 -t upload` (bzw. `house2`, `house3`) |
| dasselbe für V3 / V4 | `-e house1_v3` … bzw. `-e house1_v4` … |
| Repeater (MeshCore-Repeater mit Buschfunk-Funkwerten) | `pio run -d firmware -e repeater_v2 -t upload` (bzw. `repeater_v3`, `repeater_v4`) |
| Ausgaben mitlesen, Befehle eingeben | `pio device monitor -d firmware` (mit Mitschnitt: siehe [Funk-Fehlersuche am Laptop](#funk-fehlersuche-am-laptop)) |
| Logik-Tests auf dem PC (braucht nur `g++`) | `bash firmware/test/host/run.sh` |

Nach jedem Build liegt in `firmware/.pio/build/<env>/` zusätzlich **`buschfunk-<env>.bin`**: eine
einzige Datei mit Bootloader, Partitionstabelle und Programm, die an Adresse `0x0` geflasht wird.

**Automatischer Build** (`.github/workflows/build.yml`): Bei jedem Push laufen die PC-Tests, und
die Firmware wird für `heltec_v2`, `heltec_v3`, `heltec_v4`, `repeater_v2` sowie – mit der
Vorlage als `household.h` – für `house1` gebaut. Die fertigen `.bin`-Dateien hängen als Artefakte am Lauf.

**Repeater-Variante:** `repeater_v2/v3/v4` übersetzt keinen eigenen Quelltext (`build_src_filter =
-<*>`). MeshCores `build_as_lib.py` nimmt mit `-D BUILD_EXAMPLE=simple_repeater` das Beispiel aus
der festgeschriebenen MeshCore-Version mit. `src/repeater_config.h` wird per `-include`
vorangestellt und setzt `ADVERT_NAME`, `ADMIN_PASSWORD` (aus `household.h`) und
`DEFAULT_FLOOD_SCOPE_NAME` (= `BF_REGION`; MeshCore legt die Region beim ersten Start an und
macht sie zur Standard-Region). `DISABLE_WIFI_OTA` lässt den WLAN-Zugangspunkt für Updates weg.
Funkwerte und Sendeleistung kommen aus den Board-Varianten wie bei den Häusern.

### Tests

`firmware/test/host/test_core.cpp` prüft alles in `lib/bfcore/` – ohne Testframework, mit
Speicher- und Laufzeitprüfung des Compilers (`-fsanitize=address,undefined`). Abgedeckt sind:

- Textfunktionen (UTF-8 kürzen, Umbruch, Zeichenumsetzung fürs Display, Altersangaben)
- Tastaturbelegung Schweiz/Deutschland/US inklusive Umlaute, AltGr, Feststelltaste, Tastenwiederholung
- Kodieren/Dekodieren der Pakete, auch mit kaputten Eingaben
- Zustelllogik: Bestätigungen, Wiederholung, Duplikate, volles Postfach, Speichern/Laden
- ein **simuliertes Netz aus drei Geräten** mit Laufzeiten und Paketverlust
- Funk-Diagnose, Echo-Erkennung, Funkprotokoll, Echo-Test (Runden, Einschätzung), Ping-Runden und
  Aufzeichnung (Zeitplan, Dateinamen, Grössengrenze)

Einen einzelnen Testblock ausführen: Es gibt kein Testframework. In `main()` am Ende von
`test_core.cpp` vorübergehend die anderen `testXxx()`-Aufrufe auskommentieren.

Nicht automatisch getestet ist alles, was Hardware braucht: Funk, Display, Bluetooth, Summer.

---

## Quelltext-Übersicht

```
firmware/
├── platformio.ini             Build-Varianten, Bibliotheken, Pin- und Funk-Vorgaben
├── boards/heltec_v4.json      Board-Beschreibung für den V4 (aus MeshCore)
├── tools/merge_bin.py         erzeugt nach dem Build die Ein-Datei-Firmware
├── tools/70-buschfunk.rules   udev-Regeln für den USB-Zugriff unter Linux (siehe LINUX.md)
├── lib/
│   ├── bfcore/                Logik ohne Hardware – auf dem PC getestet
│   │   ├── bf_text.*          UTF-8, Umbruch, Seiten langer Texte, Zeichenumsetzung, Hex
│   │   ├── bf_timeline.*      Gespräch fürs Display: Empfangenes und Gesendetes, neueste zuerst
│   │   ├── bf_keymap.*        HID-Tastencodes → Zeichen (CH/DE/US), Tastenwiederholung
│   │   ├── bf_proto.*         Paketinhalte kodieren/dekodieren, Nachrichten-Kennung
│   │   ├── bf_node.*          Postfach, Bestätigungen, Wiederholung, Reichweitentest
│   │   ├── bf_diag.*          Funk-Diagnose, Funkprotokoll (/log), Echo-Erkennung
│   │   ├── bf_freq.*          Frequenzkorrektur, Frequenzabweichung und Vorschlag
│   │   ├── bf_probe.*         Echo-Test: Runden, Auswertung, Einschätzung
│   │   ├── bf_range.*         Ping-Runden an die Häuser: Antworten je Haus, Zeilen
│   │   ├── bf_record.*        Aufzeichnung: Zeitplan, Dateinamen, Grössengrenze
│   │   └── bf_regions.*       bekannte Regionsnamen (fremde Regionen erkennen)
│   └── ed25519/               Krypto-Bibliothek, die MeshCore voraussetzt (unverändert)
├── src/
│   ├── main.cpp               Start, Hauptschleife, Verdrahtung der Bausteine
│   ├── BuschMesh.*            Anbindung an MeshCore: Kanal, Region, Weiterreichen
│   ├── Ui.*                   Bildschirme, Laufschrift, Tasten, Listen (Vorlagen, Mehr)
│   ├── Buzzer.*               Tonfolgen, ohne die Hauptschleife zu blockieren
│   ├── BleLink.*              Bluetooth: Tastatur (Zentrale) und Handy (Peripherie)
│   ├── Console.*              Textbefehle für USB und Handy
│   ├── Recording.*            Aufzeichnungsdatei (LittleFS) schreiben und über USB ausgeben
│   ├── CardKb.*               optionale I2C-Tastatur
│   ├── Settings.*             Einstellungen im Dauerspeicher
│   ├── household.example.h    Vorlage für die eigenen Einstellungen
│   └── repeater_config.h      Name/Passwort/Region für die Repeater-Variante
├── tools/bfcmd.py             Befehle an ein Gerät senden, Aufzeichnungen abholen (--fetch)
└── test/host/                 PC-Tests
docs/app/                      Web-App (eine HTML-Datei, Service Worker, Manifest)
```

**Abhängigkeitsrichtung:** `bfcore` kennt nichts ausser der C++-Standardbibliothek. `bf::Node`
spricht mit der Aussenwelt nur über die Schnittstelle `bf::NodeHost` (senden, Zeit, Zufall,
Rückmeldungen). In der Firmware erfüllt `main.cpp` diese Schnittstelle, im Test ein simuliertes Netz.

**Hauptschleife** (`loop()` in `main.cpp`), ohne blockierende Aufrufe:
Funk bedienen → Echo-Test/Ping-Runden → Aufzeichnung (Zwischenstand, Datei schreiben, Auslesen)
→ Nachrichtenlogik (Fristen) → Tastatureingaben → Bluetooth-Ereignisse → Befehle von Handy/USB →
Anzeige und Ton → Postfach sichern → Akkuspannung messen → **5 ms Pause** (`BF_LOOP_PAUSE_MS`).

Die Pause ist nötig für den Empfang: Ohne sie hebt der dauernd laufende ESP32 das Rauschen am
SX1276 um 6 dB, und schwache Repeater-Pakete gehen darin unter. Nicht entfernen; mit 5 ms reichen
die Durchläufe noch für 115200 Baud und 25 Bilder/s.

Der einzige weitere Task ist `bf_kbd` in `BleLink.cpp`: Verbinden und Koppeln einer Tastatur
blockiert sekundenlang und darf die Hauptschleife nicht aufhalten. Die Übergabe läuft über
FreeRTOS-Warteschlangen.

---

## Funk und Paketformate

### Funkparameter (Vorgabe)

| | |
|---|---|
| Frequenz | 869,618 MHz |
| Bandbreite | 62,5 kHz |
| Spreizfaktor | 8 |
| Coderate | 4/8 |
| Sendeleistung | V2: 20 dBm · V3: 22 dBm · V4: 10 dBm am Chip + Verstärker ≈ 22 dBm |
| Region | `ch` |
| Sendezeit-Begrenzung | 10 % (`getAirtimeBudgetFactor()` = 9) |

Das entspricht dem MeshCore-Profil „EU/UK (Narrow)“ und der Empfehlung von meshcore.ch.
Zur Laufzeit änderbar mit `/funk` und `/region`.

### Frequenzkorrektur

Der Quarz des Heltec V2 ist ungenau: Drei gemessene Boards hörten 18 bis 20 kHz zu tief und
verpassten die Community-Repeater. Bei 62,5 kHz Bandbreite verträgt der Empfang nur etwa ±15 kHz.
Die eigenen Geräte hören sich trotzdem, weil ihre Quarze ähnlich danebenliegen.

Jedes Gerät hat deshalb eine eigene **Frequenzkorrektur** in Hz (`Settings::freq_corr_hz`,
erlaubt ±30 kHz). Der Funkchip wird auf *Netzfrequenz + Korrektur* gestellt
(`Settings::tunedFreq()`, `bf::tunedFreqMHz`). Das geschieht nur in `appApplySettings()` über
`setRadioParams()` in `main.cpp`, das den Empfang danach neu startet; `radio_init()` startet
zwar mit der Netzfrequenz, `setup()` stellt aber gleich danach um. `/funk` und `/status` zeigen
weiter die Netzfrequenz; `/status` hängt eine Korrektur ungleich 0 an
(`Funk: 869.618 MHz (+10.0 kHz Korrektur), BW 62.5 kHz, …`). Netz- und eingestellte Frequenz
müssen beide in 863–870 MHz liegen (`bf::tunedInBand`), sonst lehnen `/funk` und `/korrektur`
ab. `/funk standard` lässt die Korrektur stehen – sie gehört zum Board, nicht zum Netzprofil.

Herkunft (wie bei den anderen Einstellungen gewinnt der Dauerspeicher):

1. `/korrektur <kHz>` → NVS-Schlüssel `fcorr` (int32, Hz);
2. sonst `household.h`: `BF_FREQ_CORRECTION_KHZ_1` / `_2` / `_3` je nach `BF_DEVICE`, sonst
   `BF_FREQ_CORRECTION_KHZ` für alle (kHz als Kommazahl mit Punkt, z. B. `10.5`); ein Wert
   ausserhalb ±30 kHz bricht den Build ab (`static_assert`);
3. sonst 0.

`/korrektur standard` löscht `fcorr`, `/werkseinstellung ja` ebenso.

**Frequenzabweichung messen (nur SX1276, also Heltec V2).** Der SX1276 schätzt bei jedem
empfangenen LoRa-Paket, wie weit der Sender von der eigenen Frequenz entfernt ist (FEI, Register
0x28–0x2A). `BuschMesh::logRx()` liest den Wert über RadioLib `SX127x::getFrequencyError(false)`
(`readDeviation` in `main.cpp`) direkt nach `recvRaw()`, an derselben Stelle wie RSSI und SNR.
Das sind reine Registerzugriffe; der Empfang wird nicht gestört.

*Vorzeichen.* Angezeigt wird die **Abweichung = Sender minus eigene eingestellte Frequenz** in
kHz. Dann gilt: bessere Korrektur = jetzige Korrektur + Abweichung. Der Chip meldet das
umgekehrte Vorzeichen (positiver FEI = Sender liegt tiefer), darum Abweichung = −FEI
(`bf::deviationFromSx127xFeiHz`).

*V3/V4 (SX1262).* RadioLib liest dort ein im Datenblatt nicht beschriebenes Register; Vorzeichen
und Skalierung sind nicht belegt. `/diagnose` zeigt deshalb „wird auf diesem Funkchip nicht
gemessen“, und das Funkprotokoll lässt die Angabe weg. `/korrektur` funktioniert auch dort. Dass
der V2 den SX127x-Weg wirklich übersetzt, sichert ein `static_assert` in `main.cpp`.

*Auswertung* (`bf::FreqDeviation`, `lib/bfcore/bf_freq.*`): die letzten 16 Werte, getrennt nach
Herkunft. **Netz** = Pakete, die nicht vom eigenen Kanal sind (die Häuser leiten fremde Pakete nie
weiter, also stammen sie von Repeatern oder anderen Knoten). **Eigene Häuser direkt** = eigener
Kanal ohne Zwischenstation. Eigene Kanalpakete über eine Station zählen nicht – der letzte Sender
kann ein Haus (Relais) oder ein Repeater sein. Bei jeder Änderung der eingestellten Frequenz
werden die Werte verworfen, weil sie sich auf die alte beziehen. `/diagnose` zeigt eine Zeile

```
-- Frequenzabweichung (Sender minus eigene Frequenz, Mittel der letzten 16, Korrektur 0.0 kHz): Netz +10.2 kHz (12 Pakete), eigene Häuser direkt +0.4 kHz (5 Pakete)
-- Vorschlag: /korrektur +10.2
```

Den Vorschlag gibt es nur aus Netzpaketen (Bezug sind die Repeater mit TCXO), ab 3 Paketen und
einem Mittel von mindestens 1,5 kHz; gerundet auf 0,1 kHz und nur innerhalb ±30 kHz. Im
Funkprotokoll (`/log an`, Aufzeichnung) endet jede Empfangszeile mit `, Abw. +1.2 kHz`. Die
Aufzeichnung enthält die `/diagnose`-Zeilen alle 10 Minuten.

### Rahmen

Der Buschfunk verwendet unverändert das **MeshCore-Paketformat** (Version 1.18.0) und sendet
ausschliesslich als *Flood* (`ROUTE_TYPE_FLOOD`, mit Region `ROUTE_TYPE_TRANSPORT_FLOOD`).
Die Nutzlast eines Kanalpakets:

```
[Kanal-Kennung: 1 Byte] [MAC: 2 Byte] [verschlüsselter Inhalt: Vielfaches von 16 Byte]
```

- **Kanalschlüssel** (16 Byte): entweder 32 Hex-Zeichen direkt, oder `SHA-256(Passwort)`, erste
  16 Byte. Beginnt das Passwort mit `#`, ergibt das denselben Schlüssel wie ein gleichnamiger
  öffentlicher MeshCore-Hashtag-Kanal – also **kein** `#` voranstellen, wenn es privat bleiben soll.
- **Kanal-Kennung:** erstes Byte von `SHA-256(Schlüssel)`.
- **Verschlüsselung:** AES-128 (ECB) über den mit Nullen aufgefüllten Inhalt, davor 2 Byte
  HMAC-SHA-256 – das Verfahren von MeshCore.
- **Kanalkennung:** Das erste Byte von `SHA-256(Schlüssel)` steht unverschlüsselt am Anfang jedes
  Kanalpakets (MeshCore „channel hash“). Daran erkennen Repeater-Betreiber einen Kanal, ohne ihn
  lesen zu können, und danach sperren Kanalfilter. Es sind die ersten zwei Zeichen des Prüfcodes.
- **Prüfcode** in der Anzeige: die ersten 4 Hex-Zeichen von `SHA-256(Schlüssel)`. Dient nur dem
  Vergleich zwischen den Geräten.

### Textnachricht – `PAYLOAD_TYPE_GRP_TXT`

Identisch mit einer MeshCore-Kanalnachricht:

| Offset | Länge | Inhalt |
|---|---|---|
| 0 | 4 | Zeitstempel, Unix-Sekunden, Little Endian |
| 4 | 1 | obere 6 Bit: Texttyp (0 = Klartext); untere 2 Bit: Versuch 0–3 |
| 5 | n | `"<Absender>: <Text>"` in UTF-8 |

Absender höchstens 16 Byte, Text höchstens 140 Byte (Umlaute zählen doppelt).

### Bestätigungen und Reichweitentest – `PAYLOAD_TYPE_GRP_DATA`

| Offset | Länge | Inhalt |
|---|---|---|
| 0 | 2 | Datentyp `0xFFB5` (Little Endian) – aus dem MeshCore-Bereich für eigene Erweiterungen |
| 2 | 1 | Länge der folgenden Daten |
| 3 | 1 | Art: `1` zugestellt · `2` gelesen · `3` Test-Anfrage · `4` Test-Antwort · `5` Echo-Test · `6` Direkt-Ping · `7` Direkt-Antwort |
| 4 | 4 | Bezug: Nachrichten-Kennung bzw. Zufallszahl der Test-Anfrage oder des Echo-Tests |
| 8 | n | Name des sendenden Geräts |
| 8+n | 2 | Zufallswert („Nonce“), **nicht** in der Länge bei Offset 2 enthalten |

Die Arten `6` und `7` gehen „zero hop“ hinaus (`Mesh::sendZeroHop`, `ROUTE_TYPE_DIRECT` mit leerem
Pfad): Nur Geräte in direkter Reichweite hören sie, kein Repeater und kein Buschfunk-Relais reicht
sie weiter (`bf::isZeroHop`). Benutzt werden sie von der Aufzeichnung.

Der Zufallswert macht jede Sendung einzigartig: MeshCore verschlüsselt ohne Zufallsanteil, und
Repeater verwerfen ein Paket, dessen Hash sie schon gesehen haben. Ohne ihn käme eine wiederholte
Bestätigung an keinem Repeater mehr vorbei.

### Nachrichten-Kennung

`FNV-1a (32 Bit)` über Zeitstempel, Absender, ein Nullbyte und den Text. Sender und Empfänger
berechnen sie unabhängig voneinander; die Versuchsnummer geht nicht ein. Daran erkennt der
Empfänger Wiederholungen und der Sender, zu welcher Nachricht eine Bestätigung gehört.

### Region (Scope)

Ist eine Region gesetzt, gilt: Schlüssel = `SHA-256("#" + Name)`, erste 16 Byte;
Transport-Code = HMAC-SHA-256 über Pakettyp und Nutzlast, 2 Byte (`TransportKey::calcTransportCode`).
Das Paket geht dann als `ROUTE_TYPE_TRANSPORT_FLOOD` hinaus.

### Weiterreichen

`BuschMesh::allowPacketForward()` erlaubt das Weitersenden nur für das Paket, das unmittelbar
zuvor mit dem eigenen Kanalschlüssel entschlüsselt wurde, und nur bis zu 8 Stationen.
Abschaltbar mit `/relais aus`.

### Wie weit eine Nachricht kommt

Eine Flut-Nachricht läuft nicht „um die Welt“. Begrenzt wird sie von MeshCore selbst
(`simple_repeater`, Version 1.18):

- **Jeder Repeater sendet ein Paket höchstens einmal** (Duplikaterkennung über einen Hash aus
  Pakettyp und Nutzlast).
- **Region:** Ein Repeater reicht ein Paket mit Transport-Code nur weiter, wenn er eine Region
  mit passendem Schlüssel eingerichtet und für Flut freigegeben hat (`region allowf`). Pakete
  ohne Code reicht er nur weiter, wenn seine Platzhalter-Region `*` Flut erlaubt.
- **Stationszahl:** `flood.max` (Vorgabe 64) und `flood.max.unscoped` (für Pakete ohne Region)
  begrenzen die Zahl der Stationen; Betreiber setzen oft kleinere Werte.
- Eigene Buschfunk-Geräte reichen nur Pakete des eigenen Kanals weiter, höchstens bis Station 8.

### Echo-Erkennung und Funkprotokoll

`BuschMesh::logTx()` merkt sich den MeshCore-Paket-Hash der letzten 8 eigenen Flut-Pakete
(`bf::EchoTracker`). Hört `logRx()` innerhalb von 2 Minuten ein Paket mit demselben Hash, hat eine
andere Station es weitergesendet („Echo“). Der Zähler steht in `/status`. Das letzte Byte im
Pfad des Echos ist die Kennung der Station, die es zuletzt gesendet hat.

**`/diagnose` und Aufzeichnung.** `bf::RadioDiag` sammelt seit dem Start:

- **Häuser:** Absendername aus jedem entschlüsselten Kanalpaket (Text, Quittung, Ping/Pong) mit
  Zeit, Stationszahl und SNR (höchstens 8; der am längsten stumme wird ersetzt).
- **Nachbarn:** die Station, von der ein Flut-Paket zuletzt kam (letzter Pfad-Eintrag; bei einem
  Advert ohne Pfad der Absender selbst), mit Zeit und SNR (höchstens 16).
- **Namen:** aus gültig signierten Adverts (`onAdvertRecv`, `AdvertDataParser`) über die ersten
  3 Bytes des öffentlichen Schlüssels (höchstens 24). Bei 1-Byte-Pfadkennungen kann ein Name
  falsch zugeordnet sein; es gilt der zuletzt gelernte.
- Region der gehörten Pakete (passt / fremd / ohne), das letzte Echo und das Grundrauschen
  (`Radio::getNoiseFloor()`, von MeshCore alle 2 s neu gemessen).

Dazu kommt in `/diagnose` die Zeile „Fehlerhaft empfangen (Prüfsumme falsch)“: Pakete, die der
Funkchip erkannt, aber nicht fehlerfrei gelesen hat (`getPacketsRecvErrors()` des
MeshCore-Funktreibers, zählt seit dem Start). „Gehört“ enthält sie nicht.

Nichts davon wird gesendet oder gespeichert (ausser in einer laufenden Aufzeichnung). Die Zeilen
(`bf::peerLine`, `bf::neighbourLine`) haben feste Spaltenbreiten.

### Echo-Test

`bf::ProbeTest` (`lib/bfcore/bf_probe.*`), Taktung in `testsLoop()` in `main.cpp`. Mit
`/echotest` beginnt alle 30 s (`INTERVAL_MS`) eine Runde, höchstens 10 (`MANUAL_ROUNDS`); in der
Aufzeichnung alle 5 Minuten (`Recorder::PROBE_INTERVAL_MS`). Je Runde geht ein `GRP_DATA`-Paket
der Art `5` (`Ctrl::PROBE`) mit neuer Zufallszahl als Flut hinaus – die Zufallszahl macht jedes
Testpaket einzigartig, sonst verwürfen die Repeater es als Duplikat. Ist eine Region gesetzt,
tragen ungerade Runden den Transport-Code, gerade nicht (`sendGroup(..., use_scope=false)`).
Sobald ein Testpaket mit Region zurückgekommen ist, tragen alle weiteren Runden die Region.

Die Zahl der Testpakete ist absichtlich klein: Jedes ist eine Flut, die alle Repeater mit
passender Region weitersenden, und Betreiber sperren Kanäle, die in festem Takt senden.

- `sendProbe()` merkt sich den Paket-Hash schon beim Erzeugen; er hängt nur von Typ und Nutzlast
  ab, nicht von Pfad oder Transport-Code.
- `logTx()` meldet das Ende der Aussendung (`ProbeTest::sent`), `logTxFail()` einen Fehler.
- `logRx()` sieht jedes Paket, bevor MeshCore Duplikate verwirft. Ist es ein Echo eines
  Testpakets, zählt es für dessen Runde, auch wenn die nächste schon läuft. Der erste
  Pfad-Eintrag ist die Station, die uns gehört hat (Liste „hören uns“, je Runde einmal gezählt);
  SNR und RSSI gelten für die Station, die wir zuletzt hören.
- Alle anderen gehörten Pakete, die weder vom eigenen Kanal noch ein Echo sind, zählen als
  „fremde Pakete“. Bleibt die Zahl 0, hört das Gerät das Netz gar nicht.
- Empfänger beantworten `PROBE` nicht und leiten es nicht weiter: `onGroupDataRecv()` löscht dafür
  `_relay_candidate`.
- Die Einschätzung (`bf::probeVerdict`) bewertet die Variante, die Nachrichten benutzen (mit
  Region, wenn eine gesetzt ist): ≥ 75 % Echos *gut*, sonst *wackelig*; ohne Echo, aber Echos
  ohne Region nach mindestens zwei Runden mit Region → *Region passt nicht*; ohne jedes Echo erst
  nach 4 Runden *kein Echo* (fremde Pakete gehört) bzw. *hört nichts*.
- **Fremde Regionen erkennen:** Für Pakete mit fremdem Transport-Code probiert
  `BuschMesh::recogniseRegion` die Schlüssel aus `bf::knownRegions()` (ch, ch-de/fr/it, europe,
  dach, at, at-west, at-vbg, at-t, de, it, it-lo, it-li, eu, li, fl). Treffer erscheinen im
  Funkprotokoll („fremde Region at-vbg“), auch bei eigenen Sendungen, und in `/diagnose`.
- `/echotest` endet von selbst eine Runde nach dem zehnten Testpaket (nach 5 Minuten; das letzte
  Paket hat so noch 30 s Zeit für sein Echo) oder vorher mit `/echotest aus`. Ohne Rundengrenze
  (Aufzeichnung) endet der Test spätestens nach 60 Minuten (`DURATION_MS`). Jede abgeschlossene
  Runde geht als `-- `-Zeile an USB und Handy (`bf::probeRoundLine`), am Ende eine
  Zusammenfassung mit Einschätzung (`bf::verdictLong`).

`/log an` schreibt jedes gehörte und gesendete Paket als Zeile auf USB und Handy
(`bf::describeRx`, `bf::describeTx`), u. a. mit Pfad, Signal und ob der Transport-Code zur
eingestellten Region passt; dazu die Namen aus Adverts (`Funk -- Advert: [c2a17f] Name`). Das
Protokoll sendet selbst nichts.

### Aufzeichnung

Zeitplan und Buchhaltung in `bf::Recorder` (`lib/bfcore/bf_record.*`), Datei in
`src/Recording.*`, Ablauf in `appRecordStart`/`recordLoop`/`finishRecording` in `main.cpp`.

- **Start** über das Menü (*Aufzeichnung 60 Min.*) oder `/aufzeichnung start`. Ein laufender
  `/echotest` wird beendet; während der Aufzeichnung lehnt `/echotest` ab.
- **Ablauf** (60 Minuten, `DURATION_MS`): Echo-Test mit einem Testpaket alle 5 Minuten
  (`PROBE_INTERVAL_MS`, 12 Stück, abwechselnd mit/ohne Region wie oben), dazu jede Minute
  (`PING_INTERVAL_MS`, das erste Mal nach 30 s, `PING_DELAY_MS`) ein Direkt-Ping
  (`bf::RangeTest`, zero hop, Art `6`) an die anderen Häuser.
  Das Funkprotokoll läuft mit (`updateRadioLog`), ausserdem alles, was `appBroadcast` meldet
  (Nachrichten, Bestätigungen, Runden). Alle 10 Minuten (`SUMMARY_MS`) ein Zwischenstand mit
  `console::status` und `console::diagnose`, am Ende dasselbe plus Echo-Test-Zusammenfassung,
  Einschätzung, Stationen, die uns weitergesendet haben, und Ping-Zusammenfassung.
- **Datei:** LittleFS auf der Datenpartition `spiffs` der Standard-Partitionstabelle (V2/V3
  1,5 MB, V4 grösser). Name `/rec-0007.txt`, fortlaufend nummeriert. Jede Zeile beginnt mit
  `[mm:ss] ` seit dem Start. Zeilen sammeln sich im RAM und werden alle 5 s oder ab 2 kB aus der
  Hauptschleife angehängt (öffnen, schreiben, schliessen – ein Stromausfall verliert höchstens
  die letzten Sekunden). Grenze 400 kB je Datei (`MAX_FILE_BYTES`); 8 kB bleiben für den
  Schlussblock reserviert, danach endet die Aufzeichnung mit „Datei voll“. Vor dem Start werden
  die ältesten Dateien gelöscht, bis höchstens 4 übrig sind und 432 kB frei sind.
- **Auslesen:** `/aufzeichnung lesen [Nr|alle]` gibt die Datei zwischen
  `-- Aufzeichnung 7 Anfang (… Byte)` und `-- Aufzeichnung 7 Ende` über USB aus, stückweise so
  viel, wie der Sendepuffer gerade nimmt (`Serial.availableForWrite`). Andere USB-Ausgaben
  (`appBroadcast`) werden so lange zurückgehalten. `tools/bfcmd.py PORT --fetch [Nr|alle] [Ordner]`
  speichert jede Datei als `logs/rec-<Gerät>-<Nr>.txt`.
- **Anzeige:** Fusszeile des Ruhe-Bildschirms `Aufz 42:10  P123  E4` (`bf::recordStatusLine`,
  höchstens 24 Zeichen à 5 px); am Ende Ton und Hinweis.
- Ein Neustart beendet die Aufzeichnung ohne Schlussblock; sie läuft danach nicht weiter.

### Funk-Fehlersuche am Laptop

**Mitschnitt mit Uhrzeit in eine Datei** (landet in `firmware/`, Name `platformio-device-monitor-*.log`):

```bash
pio device monitor -d firmware -f time -f log2file -f esp32_exception_decoder
```

Danach z. B. `/log an`, `/echotest` oder `/test` eingeben. Den Mitschnitt kann man weitergeben;
er enthält keine Passwörter, solange man nicht `/schluessel` oder `/kanal` eintippt.

**MeshCore-eigene Ausgaben** (für tiefere Fehlersuche, nicht für den Alltag): MeshCore kennt die
Schalter `MESH_DEBUG` (interne Meldungen, `DEBUG: …`) und `MESH_PACKET_LOGGING` (eine Zeile je
gehörtem/gesendetem Paket mit Länge, Typ, SNR, RSSI und Paket-Hash). Ohne Änderung an
`platformio.ini` einschalten:

```bash
PLATFORMIO_BUILD_FLAGS="-D MESH_DEBUG=1 -D MESH_PACKET_LOGGING=1" pio run -d firmware -e house1 -t upload
```

Das übersetzt alles neu. Zurück zur normalen Firmware: denselben Befehl ohne die Variable. Die
zusätzlichen Zeilen erscheinen nur am USB-Kabel, nicht am Handy, und mischen sich mit der Konsole.

**Was beim Lesen hilft** (Verhalten von MeshCore 1.18.0, am Quelltext geprüft):

- Kanalpakete werden *vor* dem Entschlüsseln auf Duplikate geprüft (`wasSeen` über Pakettyp und
  Nutzlast, ohne Pfad). Ein Echo des eigenen Pakets erreicht deshalb nie die Nachrichtenlogik;
  zu sehen ist es nur im Funkprotokoll (`logRx` läuft vor der Duplikatprüfung).
- Eigene Pakete markiert MeshCore schon beim Senden als „gesehen“.
- Eine Wiederholung derselben Nachricht hat eine andere Versuchsnummer im verschlüsselten Teil und
  damit einen anderen Paket-Hash. Repeater verwerfen sie also nicht als Duplikat.
- Der Transport-Code (Region) hängt nur von Typ und Nutzlast ab; derselbe Inhalt ergibt in jeder
  Wiederholung einen neuen Code.
- Die Sende-Bremse (höchstens 10 %) ist ein Topf mit höchstens 6 Minuten Sendezeit je Stunde,
  der sich mit 10 % der verstrichenen Zeit wieder füllt. Ist er leer, verzögert MeshCore das Senden; `/status` zeigt das nicht direkt, im
  Funkprotokoll erscheint die `>>`-Zeile dann später.
- „Gehört“ zählt jedes Paket, das der Funkchip fehlerfrei empfangen hat, auch fremde. Bleibt die
  Zahl bei 0, liegt es an Funkparametern, Antenne oder Standort, nicht an Kanal oder Region.
  Steigt dabei „Fehlerhaft empfangen“ in `/diagnose`, kommt Funk an, ist aber nicht lesbar.

### Ideen für die Fehlersuche (nicht eingebaut)

- **Einschätzung „Nur kaputte Pakete“ im Echo-Test:** ein eigenes Urteil, wenn kein fremdes Paket
  gehört wird, der Fehlerzähler aber steigt. Weggelassen, weil die Zahl schon in `/diagnose` und
  damit in jeder Aufzeichnung steht.
- **Display-Seite** mit fremden und kaputten Paketen und der Frequenzabweichung. Weggelassen:
  Auswertung gehört in die Aufzeichnung, nicht aufs Display.

---

## Zustelllogik

Alles in `lib/bfcore/bf_node.cpp`.

| Ereignis | Reaktion |
|---|---|
| Neue Textnachricht | ins Postfach, Alarm; nach **1,5–5 s** (zufällig) „zugestellt“ senden |
| Bereits bekannte Textnachricht (Wiederholung) | kein Alarm; „zugestellt“ bzw. – falls schon quittiert – „gelesen“ erneut senden |
| Tastendruck / `/ok` | Nachricht als gelesen markieren, „gelesen“ senden |
| Bestätigung trifft ein | beim passenden Postausgangs-Eintrag das Haus vermerken |
| Zu wenige Bestätigungen | Text erneut senden nach **60 s**, dann **120 s**, dann **240 s** (höchstens 4 Sendungen) |
| Danach immer noch zu wenige | „keine Bestätigung!“ |

**Verlauf löschen** (nur als Befehl `/verlauf löschen`, `Node::clearHistory()`) entfernt alle
gelesenen empfangenen und alle
abgeschlossenen gesendeten Nachrichten. Ungelesene Nachrichten und Sendungen, die noch auf
Bestätigung warten, bleiben. Die Kennungen der gelöschten Nachrichten merkt sich das Gerät bis zum
nächsten Neustart: Trifft noch eine Wiederholung ein, wird sie erneut bestätigt, löst aber keinen
neuen Alarm aus.

„Genug“ heisst: so viele verschiedene Häuser haben mindestens „zugestellt“ gemeldet, wie mit
`/partner` eingestellt (Vorgabe 2).

| Grenze | Wert |
|---|---|
| Postfach (empfangen) | 12 Nachrichten; die älteste gelesene wird verdrängt |
| Postausgang | 4 Nachrichten |
| Erinnerungston | alle 30 s, nach 5 Minuten alle 2 Minuten |
| Echo-Test (`/echotest`) | 10 Testpakete im Abstand von 30 s, dann Ende |
| Aufzeichnung | 60 Minuten; alle 5 Minuten ein Testpaket (12), jede Minute ein Direkt-Ping |

**Zeit.** Die Geräte haben keine Echtzeituhr. Zeitstempel dienen nur der Unterscheidung von
Nachrichten. Trifft ein Paket mit späterem Zeitstempel ein, wird die eigene Uhr vorgestellt; mit
`/zeit` (die Web-App macht das beim Verbinden automatisch) kann man sie stellen. Die Angabe
„vor 5 Min“ rechnet mit der Laufzeit seit dem Einschalten. Nach einem Neustart steht bei alten
Nachrichten deshalb „früher“.

---

## Bluetooth

Bibliothek: NimBLE-Arduino 1.4.3. Der Gerätename ist `Buschfunk-<Name>`.

**Sicherheit:** Bonding und LE Secure Connections für beide Rollen. Schutz gegen
Man-in-the-Middle verlangt das Gerät nur vom Handy; Tastaturen ohne Code-Eingabe koppeln ohne
diesen Schutz und werden dafür nur aus der Nähe (≥ −80 dBm) angenommen.
Das Gerät meldet sich als „nur Anzeige“; der sechsstellige Code wird bei jedem Start neu
ausgewürfelt und erscheint im Display, sobald eine Kopplung läuft.

### Tastatur (Gerät ist Zentrale)

- Die Firmware spricht nur Bluetooth Low Energy – auch auf dem V2, dessen Prozessor Bluetooth
  Classic könnte.
- Sucht in 30-Sekunden-Abschnitten (40 ms Lauschen je 160 ms) nach Geräten, die den HID-Dienst
  `0x1812` oder das Erscheinungsbild „Tastatur“ ankündigen.
- Unbekannte Tastaturen werden nur bei gutem Empfang (≥ −80 dBm, also in der Nähe) angenommen.
- Bis zu 3 gekoppelte Tastaturen werden gemerkt und verbinden sich von selbst wieder.
- Abonniert alle Eingabe-Reports (`0x2A4D`) und den Boot-Tastatur-Report (`0x2A22`).
  Ausgewertet werden Reports mit genau 8 Byte: `[Modifier][reserviert][6 Tastencodes]`.

### Handy (Gerät ist Peripherie)

Nordic UART Service:

| | UUID | Richtung |
|---|---|---|
| Dienst | `6E400001-B5A3-F393-E0A9-E50E24DCCA9E` | |
| RX | `6E400002-…` | Handy → Gerät (schreiben, nur verschlüsselt und authentifiziert) |
| TX | `6E400003-…` | Gerät → Handy (Benachrichtigung) |

Es ist höchstens ein Handy gleichzeitig verbunden. Jede Zeile endet mit `\n`.

### Zeilenprotokoll (Handy und USB gleich)

Eingabe: Eine Zeile, die nicht mit `/` beginnt, ist eine Nachricht an alle. Alles andere ist ein Befehl.

Ausgabe – das erste Zeichenpaar verrät die Art:

| Präfix | Bedeutung | Beispiel |
|---|---|---|
| `<< ` | Nachricht empfangen | `<< Elternhaus: Strom ist weg, uns geht es gut` |
| `>> ` | eigene Nachricht gesendet | `>> Wir kommen vorbei` |
| `** ` | Ereignis | `** Elternhaus: gelesen` |
| `-- ` | Auskunft / Antwort auf einen Befehl | `-- Name: Eigenhaus` |

Die Web-App in `docs/app/index.html` wertet genau diese Präfixe aus. Wird am Gerät mit der Taste
quittiert, meldet es `-- Am Gerät quittiert, noch N ungelesen.`; daran passt die Web-App ihre
Anzeige der ungelesenen Nachrichten an.

---

## Befehle

Eingabe per USB (`pio device monitor -b 115200`), in der Web-App oder in einer beliebigen
BLE-Terminal-App.

**Alltag**

| Befehl | Wirkung |
|---|---|
| *beliebiger Text* | als Nachricht an alle senden |
| `/ok` | alle neuen Nachrichten quittieren |
| `/verlauf` | letzte empfangene und gesendete Nachrichten |
| `/verlauf löschen` | gelesene und abgeschlossene Nachrichten löschen (nur als Befehl; im Menü steht *Zurücksetzen*) |
| `/status` | Einstellungen, Funkstatistik, Akku |
| `/test` | Reichweitentest |
| `/hilfe` | Befehlsübersicht |

**Fehlersuche**

| Befehl | Wirkung |
|---|---|
| `/aufzeichnung start` · `/aufzeichnung stop` | Aufzeichnung (60 Min.) starten bzw. vorzeitig beenden – wie der Eintrag unter *Mehr ...* |
| `/aufzeichnung liste` | Aufzeichnungen auf dem Gerät mit Grösse, freier Speicher |
| `/aufzeichnung lesen [Nr\|alle]` | Aufzeichnung über USB ausgeben (ohne Nr die neueste) |
| `/aufzeichnung löschen` | alle Aufzeichnungen löschen |
| `/diagnose` | gehörte Häuser und direkt gehörte Stationen, Region, Echos, Rauschen, fehlerhaft empfangene Pakete, Frequenzabweichung (nur V2) mit Vorschlag für `/korrektur` |
| `/log <an\|aus>` | Funkprotokoll: jedes gehörte und gesendete Paket anzeigen (bis Neustart) |
| `/echotest`, `/echotest aus` | Echo-Test starten (10 Testpakete im Abstand von 30 s, endet von selbst) bzw. vorher beenden; jede Runde erscheint als Zeile |

**Einrichten**

| Befehl | Wirkung |
|---|---|
| `/name <Name>` | Gerätename, 1–16 Zeichen |
| `/kanal <Passwort>` | Kanalschlüssel aus Passwort (mind. 8 Zeichen), 32 Hex-Zeichen oder `#Name` (MeshCore-Hashtag-Kanal) |
| `/kanal neu` | Zufallsschlüssel erzeugen und anzeigen |
| `/partner <0–8>` | wie viele Häuser bestätigen sollen |
| `/region <Name>` · `/region aus` | MeshCore-Region |
| `/schnell <1–4> <Text>` | Vorlage ändern (die fertigen Nachrichten der Liste „Vorlage senden“) |
| `/ton <0\|1\|2>` | 0 stumm · 1 nur bei Eingang · 2 mit Erinnerung |
| `/layout <ch\|de\|us>` | Tastaturbelegung |
| `/drehen <an\|aus>` | Anzeige um 180° drehen |
| `/tastatur neu` | Tastatur-Kopplungen löschen, Koppel-Bildschirm zeigen (wie der Eintrag *Tastatur koppeln* unter *Mehr ...*) |
| `/tastatur suchen` | 60 s lang Bluetooth-Geräte mit Namen oder Tastatur-Merkmal anzeigen und warum sie (nicht) gekoppelt werden; jeder Kopplungsschritt erscheint ohnehin als Zeile |

**Für Fortgeschrittene**

| Befehl | Wirkung |
|---|---|
| `/funk <MHz> <kHz> <SF> <CR>` · `/funk standard` | Funkparameter (863–870 MHz, auch mit Korrektur); `standard` lässt die Frequenzkorrektur stehen |
| `/korrektur` · `/korrektur <kHz>` · `/korrektur standard` | Frequenzkorrektur dieses Boards anzeigen bzw. setzen (z. B. `+10.5`, `-3`, `0`; Komma geht auch; ±30 kHz), wirkt sofort und wird gespeichert; `standard` = Wert aus `household.h` bzw. 0. Siehe [Frequenzkorrektur](#frequenzkorrektur) |
| `/leistung <dBm>` | Sendeleistung am Funkchip, −9 dBm bis zur Vorgabe des Boards (V2 20, V3 22, V4 10 – beim V4 kommt der Verstärker dazu); höher geht nicht |
| `/relais <an\|aus>` | eigene Kanalpakete weiterreichen |
| `/pfad <1\|2\|3>` | Grösse der MeshCore-Pfadkennung in Byte (Vorgabe 2) |
| `/schluessel` | Kanalschlüssel als Hex anzeigen |
| `/zeit <Unix-Sekunden>` | Uhr stellen |
| `/vergessen` | alle Bluetooth-Kopplungen löschen |
| `/taste grün` · `/taste grün lang` · `/taste rot` · `/taste rot lang` | zum Testen: drückt die Taste, ohne das Gerät anzufassen (grün = OK, rot = Menü; `ok`, `menü`, `menu` gehen auch). Aus der Ruhe-Anzeige weckt der erste Druck nur, wie am Gerät |
| `/bild` | zum Testen: gibt aus, was das Display zeigt – eine Zeile `BILD 128x64`, dann 64 Zeilen mit je 32 Hex-Zeichen (eine Pixelzeile, höchstes Bit = linkes Pixel), dann `BILD ENDE`. Das Bild wird 150 ms nach dem Befehl festgehalten (ein `/taste` davor ist dann gezeichnet) und in kleinen Stücken ausgegeben, damit die Hauptschleife nicht stockt (`bf::screenRowHex`, Test `testScreenRowHex`) |
| `/neustart` | Neustart |
| `/werkseinstellung ja` | zurücksetzen wie der Menüeintrag *Zurücksetzen*: Nachrichten, Bluetooth-Kopplungen, Aufzeichnungen und alle Einstellungen löschen, dann Neustart (siehe [Gespeicherte Daten](#gespeicherte-daten)) |

Kurzformen: `/help`, `/?`, `/diag`, `/echo`, `/aufz`, `/scope`, `/schlüssel`, `/verlauf leeren`.

---

## Gespeicherte Daten

Dauerspeicher (NVS), Namensraum `buschfunk`. Ein gespeicherter Wert hat Vorrang vor `household.h`;
*Zurücksetzen* (Menü *Mehr ...*, mit Rückfrage) und `/werkseinstellung ja` rufen beide
`appFactoryReset()` auf. Danach ist das Gerät wie frisch aufgespielt: Eine laufende Aufzeichnung
wird beendet, alle Aufzeichnungsdateien werden gelöscht, alle Bluetooth-Bindungen (Tastaturen und
Handys) entfernt und der ganze Namensraum geleert – Nachrichten, Einstellungen, Vorlagen,
Geräteschlüssel `ident` (wird beim Neustart neu erzeugt). Es gelten wieder die einkompilierten
Werte aus `household.h`; ein Gerät ohne `household.h` ist danach „nicht eingerichtet“. Einzige
Ausnahme: `lastts` bleibt, sonst würden die anderen Häuser die nächste Vorlage als Wiederholung
einer alten verwerfen. Bis zum Neustart (etwa 1 s) schreibt die Hauptschleife das Postfach nicht
mehr zurück (`factory_reset_done`).

| Schlüssel | Inhalt |
|---|---|
| `name`, `key`, `scope`, `partners` | Name, Kanalschlüssel (16 Byte), Region, Zahl der Partner |
| `freq`, `bw`, `sf`, `cr`, `pwr` | Funkparameter (`freq` = Netzfrequenz ohne Korrektur) |
| `fcorr` | Frequenzkorrektur dieses Boards in Hz (int32, `/korrektur`) |
| `layout`, `sound`, `relay`, `rotate`, `phs` | Bedien- und Netzoptionen (`layout`: 0 = de, 1 = us, 2 = ch) |
| `q0`–`q3` | Vorlagen |
| `ident` | MeshCore-Geräteschlüssel (wird beim ersten Start erzeugt) |
| `inbox` | Postfach |
| `lastts` | höchster je benutzter Zeitstempel |
| `kbds` | Adressen der gekoppelten Tastaturen |

Die Bluetooth-Bindungen selbst verwaltet NimBLE in einem eigenen Namensraum. Aufzeichnungen
liegen als Dateien in LittleFS (siehe [Aufzeichnung](#aufzeichnung)); `/aufzeichnung löschen`
entfernt nur sie, das Zurücksetzen entfernt sie mit (wird gerade eine Aufzeichnung über USB
ausgelesen, bleiben die Dateien stehen).

---

## Anschlüsse

| Funktion | V2 | V3 / V4 | Festgelegt in |
|---|---|---|---|
| Summer (PWM, LEDC-Kanal 4) | 17 | 4 | `BF_BUZZER_PIN` |
| zweiter Summer-Draht, gegenphasig (Vorgabe; GND geht auch, leiser) | 13 | – (GND) | `BF_BUZZER_PIN2` |
| zusätzlicher Taster gegen GND („OK“, wirkt wie PRG) | 23 | 6 | `BF_EXT_BUTTON_PIN` |
| zweiter Taster „Menü“ gegen GND (wahlweise) | 22 | – (nicht belegt) | `BF_MENU_BUTTON_PIN` |
| CardKB SDA / SCL (zweiter I2C-Bus) | 33 / 32 | 41 / 42 | `BF_CARDKB_SDA` / `BF_CARDKB_SCL` |
| LED | 25 | 35 | `BF_LED_PIN` |
| Taste „PRG“ | 0 | 0 | Board |
| OLED SDA / SCL / Reset | 4 / 15 / 16 | 17 / 18 / 21 | Board |
| Funkchip | SX1276: 5, 14, 18, 19, 26, 27, 35 | SX1262: 8–14 | Board |
| Akkumessung | abgeschaltet | über MeshCore-Boardklasse | `BF_BATTERY_SENSE` |

**Lauter Summer (V2):** GPIO 13 bekommt dasselbe PWM-Signal wie GPIO 17, über die GPIO-Matrix
invertiert (`esp_rom_gpio_connect_out_signal`, Signal `LEDC_HS_SIG_OUT0_IDX + 4`). Liegt der
zweite Draht des Piezos an 13 statt an GND, sieht er 6,6 V Spitze-Spitze statt 3,3 V (etwa
+6 dB). In Pausen liegt 13 auf LOW, am Piezo steht dann keine Gleichspannung. Nur für Piezos,
nicht für Magnet-Summer oder aktive Summer (die brauchen eine Seite an GND). Am Heltec V2.0 hängt
an GPIO 13 vermutlich der Spannungsteiler der Akkumessung; die ist beim V2 abgeschaltet.

Die Buschfunk-Anschlüsse lassen sich je Board in `platformio.ini` ändern (`-1` schaltet Summer
bzw. Taster ab).

**Zwei Tasten** – überall dieselbe Logik. Das Display nennt sie nach ihrer Farbe: `Grün` (OK,
GPIO 23) und `Rot` (Menü, GPIO 22) (`BTN_OK`, `BTN_MENU` in `Ui.cpp`). Im Quelltext und in dieser
Tabelle heissen sie OK und Menü.

| Taste | Wirkung |
|---|---|
| OK kurz | „ja/weiter“: Alarm = gelesen; Startbild und ältere Nachrichten = nächstältere (bei langem Text zuerst die nächste Seite); Liste = markierten Eintrag nehmen; Schreiben = senden wie Enter; Reichweitentest = fertig; Status = nächste Seite; Koppeln = abbrechen |
| Menü kurz | öffnet die Liste „Vorlage senden“ (von Startbild, Alarm, älteren Nachrichten, Reichweitentest, Status); in einer Liste = nächster Eintrag; beim Schreiben nur der Hinweis „Enter oder Grün = senden“ |
| Menü lang | von überall zurück zum Startbild (beim Schreiben wird der Text verworfen, das Koppeln abgebrochen) |
| OK lang | Ein-Tasten-Bedienung: wirkt wie Menü kurz. In einer so geöffneten Liste gilt kurz = weiter, lang = nehmen (`_menu_two_buttons`). Beim Schreiben: nur auf Boards ohne Menü-Taste (`BF_MENU_BUTTON_PIN < 0`) verwirft es den Text, sonst der Hinweis wie bei Menü kurz |

Der erste Druck aus der Ruhe-Anzeige weckt nur. Entprellung und kurz/lang: `bf::Button`
(`bf_button.h`, 30 ms, 800 ms), getestet in `testButton`.

**Bildschirme.** Jeder Bildschirm hat Kopfzeile, Inhalt (Zeilen bei y = 22/32/42/52,
6×10, 21 Zeichen) und eine Fusszeile in 5×7 (Grundlinie 63, höchstens 25 Zeichen), die sagt, was
die Tasten tun. Auf Boards ohne Menü-Taste steht dort `kurz=`/`lang=` statt `Grün=`/`Rot=`.

```
                 Nachricht kommt                 OK / Antwort gesendet
   Ruhe-Anzeige ─────────────────▶ ALARM (Laufschrift) ─────────────▶ STARTBILD
        ▲  3 Min. ohne Eingabe                                         │  ▲
        └──────────────────────────────────────────────────────────────┘  │
                                                                          │
   STARTBILD ── OK ──▶ ÄLTERE NACHRICHT 2/N ── OK ──▶ … ── OK (nach der ältesten) ──▶ STARTBILD
   STARTBILD ── Menü ─▶ VORLAGE SENDEN ── OK auf Vorlage ──▶ senden ──▶ STARTBILD
                           │  ▲  „Mehr ...“ / „Zurück“
                           ▼  │
                          MEHR ── Reichweitentest · Tastatur koppeln · Status · Aufzeichnung · Zurücksetzen
   Tippen (Tastatur) ──▶ SCHREIBEN ── Enter/OK ──▶ senden ──▶ STARTBILD      (Esc / Menü lang = verwerfen)
   von überall: Menü lang ──▶ STARTBILD;  Listen, ältere Nachrichten, Status: nach 60 s ohne Eingabe ──▶ STARTBILD
```

- **Startbild** (`drawHome`): die neueste Nachricht des Gesprächs, empfangen oder gesendet.
  Empfangen: `<Absender> <Alter>:` und bis zu drei Zeilen Text. Gesendet: `Gesendet <Alter>:`,
  eine Zeile Text, zwei Zeilen Bestätigungen (`drawPeers`). Ohne Nachricht: „Noch keine
  Nachricht“. Fusszeile: `Grün=Ältere  Rot=Vorlagen`; bei höchstens einer Nachricht nur
  `Rot=Vorlagen`; ist eine Tastatur bekannt (verbunden oder gekoppelt, oder CardKB steckt):
  `Tippen oder Rot=Vorlagen`; während einer Aufzeichnung deren Statuszeile.
- **Reihenfolge** (`bf::buildTimeline`, `bf_timeline.*`, Test `testTimeline`): Postfach und
  Ausgang werden nach Laufzeit-Stempel gemischt (`rx_uptime_s`, `sent_uptime_s`). Empfangenes
  von vor dem letzten Neustart ist älter als alles aus dem laufenden Betrieb; bei gleichem
  Stempel gilt das Gesendete als neuer.
- **Ältere Nachricht**: derselbe Inhalt wie das Startbild, Kopfzeile `Ältere Nachricht` und
  `n/N` (Platz 1 ist das Startbild). Lange empfangene Texte werden in Seiten zu drei Zeilen
  geteilt (`bf::paginate`, Test `testPaginate`); folgt noch etwas, ist die dritte Zeile
  höchstens 18 Zeichen lang, und rechts steht `>>`.
- **Listen**: vier Zeilen, Kopfzeile mit Titel und `n/N`. Ebene 1 „Vorlage senden“: die
  Vorlagen, `Mehr ...`, `Zurück`. Ebene 2 „Mehr“: Reichweitentest, Tastatur koppeln, Status
  anzeigen, Aufzeichnung 60 Min./beenden, Zurücksetzen, `Zurück` (zur Ebene 1).
  Fusszeile je nach Eintrag `Grün=Senden|Öffnen|Zurück  Rot=Weiter`, mit einer Taste
  `kurz=Weiter  lang=…`.
- **Zurücksetzen**: OK auf dem Eintrag zeigt ein eigenes Bild statt der Liste
  (`_confirm_clear`): Kopfzeile `Zurücksetzen`, darunter „Wirklich / zurücksetzen? /
  Nachrichten, Tastatur / + Einstellungen weg.“, Fusszeile `Grün=Ja  Rot=Nein` bzw.
  `kurz=Nein  lang=Ja`. Ja ruft
  `appFactoryReset()` auf (siehe [Gespeicherte Daten](#gespeicherte-daten)), Nein führt zurück
  in die Liste; nach 60 s ohne Eingabe erscheint das Startbild, ohne dass etwas gelöscht wird.
- **Antwort gilt als gelesen**: Wird die Liste oder das Schreiben aus dem Alarm heraus begonnen
  und dann gesendet, quittiert das Gerät die angezeigte Nachricht (`_reply_to`, `appAck`).
- **Reichweitentest**: je Antwort eine Zeile `<Name>: direkt ✓` oder `<Name>: N Stat. ✓`, oben
  rechts eine Uhr, die bei 1:30 stehen bleibt (oder sobald alle `/partner` Häuser geantwortet
  haben). Bis dahin `warte auf Antworten..`, danach `N Haus/Häuser ohne Antwort`. Das Ergebnis
  bleibt stehen bis OK/Menü, längstens 10 Minuten.
- **Rückkehr von selbst**: Listen, ältere Nachrichten und Status nach 60 s ohne Eingabe;
  Schreiben nach 10 Minuten; Koppeln nach 3 Minuten; Ruhe-Anzeige nach 3 Minuten auf dem
  Startbild; der Alarm bleibt.

Beim **V2** GPIO 12 und 2 meiden (bestimmen das Startverhalten). Beim **V4** sind zusätzlich die
GPIOs 2, 5, 7 und 46 vom Sendeverstärker belegt.

---

## Abhängigkeiten

Alle Versionen sind in `platformio.ini` festgeschrieben, damit ein späterer Build dasselbe ergibt.

| Bibliothek | Version | Lizenz | Zweck |
|---|---|---|---|
| [MeshCore](https://github.com/meshcore-dev/MeshCore) | 1.18.0 (Commit `81dbae59`) | MIT | Funkprotokoll |
| [RadioLib](https://github.com/jgromes/RadioLib) | Commit `6d893483` (wie von MeshCore verwendet) | MIT | Treiber für den Funkchip |
| [NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino) | 1.4.3 | Apache-2.0 | Bluetooth |
| [U8g2](https://github.com/olikraus/u8g2) | 2.36.18 | BSD-2-Clause | Display und Schriften |
| Arduino-ESP32 | 2.0.17 (PlatformIO `espressif32@6.11.0`) | LGPL-2.1 | Grundsystem, LittleFS |
| [Adafruit SSD1306](https://github.com/adafruit/Adafruit_SSD1306) | 2.5.13 | BSD | nur Repeater-Variante: Display des MeshCore-Repeaters |

### MeshCore aktualisieren

1. In `platformio.ini` den Commit hinter `MeshCore.git#` ändern.
2. Prüfen, ob MeshCore eine andere RadioLib-Version verlangt, und diese ebenfalls anpassen.
3. Bauen. Berührungspunkte mit MeshCore sind nur `BuschMesh.*` und der Anfang von `main.cpp`
   (`target.h`, `radio_init()`, `board`, `rtc_clock`).
